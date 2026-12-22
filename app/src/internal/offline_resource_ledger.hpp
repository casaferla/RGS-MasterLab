#pragma once
// AM-PAR A3 foundation: owner-only logical reservation ledger.
// No OS allocation guarantee, DSP scheduling or M10 attempt authority.
// The coordinator must attest destruction before releasing live bytes.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <cstddef>
#include <optional>

namespace rgsml::app::offline {
class ResourceLedger final {
public:
    using Clock=std::chrono::steady_clock;
    using Bytes=std::uint64_t;
    struct Envelope { Bytes ram{},commit{}; };
    struct Sample {
        Clock::time_point at;
        Envelope available, reserve;
        bool audio_healthy{};
    };
    struct Ticket {
        std::shared_ptr<const void> owner;
        std::uint64_t epoch{},sequence{};
    };
    enum class State { reserved,live,retiring };
    ResourceLedger()=default;
    ResourceLedger(const ResourceLedger&)=delete;
    ResourceLedger& operator=(const ResourceLedger&)=delete;
    ResourceLedger(ResourceLedger&&)=delete;
    ResourceLedger& operator=(ResourceLedger&&)=delete;
    static constexpr auto max_sample_age=std::chrono::milliseconds{1500};
    static constexpr auto cooldown=std::chrono::seconds{10};
    [[nodiscard]] bool begin(std::uint64_t epoch) noexcept {
        if(!entries_.empty()||epoch==0||epoch<=epoch_)return false;
        epoch_=epoch;next_=0;draining_=false;sample_.reset();
        pressured_=false;healthy_since_.reset();return true;
    }
    void drain() noexcept {draining_=true;}
    [[nodiscard]] bool sample(Sample s,Clock::time_point now) noexcept {
        if(!epoch_||draining_||s.at>now||now-s.at>max_sample_age||
           (sample_&&s.at<=sample_->at))return false;
        const bool gap=sample_&&s.at-sample_->at>max_sample_age;
        sample_=s;
        if(!healthy(s)) {pressured_=true;healthy_since_.reset();}
        else if(pressured_){
            if(!healthy_since_||gap)healthy_since_=s.at;
            if(s.at-*healthy_since_>=cooldown){pressured_=false;healthy_since_.reset();}
        }
        return true;
    }
    // Capacity quotation and atomic batch reservation use the SAME ledger,
    // including retained live/reserved/retiring entries and pressure state.
    // The per-lane envelope is a caller estimate, not an OS allocation bound.
    [[nodiscard]] std::uint32_t max_admissible_lanes(Envelope per_lane,
        std::uint32_t cap,Clock::time_point now)const noexcept {
        if(!cap||(!per_lane.ram&&!per_lane.commit)||!admissible(now))return 0;
        const auto room=[](Bytes available,Bytes reserve,Bytes charged,Bytes per){
            return per?(available-reserve-charged)/per:
                (std::numeric_limits<Bytes>::max)();
        };
        // admissible() already proved subtraction is safe.
        return static_cast<std::uint32_t>(std::min<Bytes>({cap,
            room(sample_->available.ram,sample_->reserve.ram,total_.ram,per_lane.ram),
            room(sample_->available.commit,sample_->reserve.commit,total_.commit,per_lane.commit)}));
    }
    [[nodiscard]] std::optional<Ticket> reserve_lanes(Envelope per_lane,
        std::uint32_t lanes,Clock::time_point now) {
        if(!lanes||max_admissible_lanes(per_lane,lanes,now)!=lanes)return {};
        // Capacity proof above bounds both products by actual headroom.
        return reserve({per_lane.ram*lanes,per_lane.commit*lanes},now);
    }
    [[nodiscard]] std::optional<Ticket> reserve(Envelope need,Clock::time_point now) {
        if((!need.ram&&!need.commit)||!admissible(now)||!fits(need,*sample_)||
           next_==std::numeric_limits<std::uint64_t>::max())return {};
        const auto id=next_+1;
        entries_.emplace(id,Entry{need,State::reserved});
        next_=id;total_.ram+=need.ram;total_.commit+=need.commit;
        return Ticket{identity_,epoch_,id};
    }
    [[nodiscard]] bool materialize(Ticket t,Clock::time_point now) noexcept {
        auto it=find(t);
        if(it==entries_.end()||it->second.state!=State::reserved||!admissible(now)||
           !fits({},*sample_))return false;
        it->second.state=State::live;return true;
    }
    [[nodiscard]] bool abandon(Ticket t) noexcept {
        auto it=find(t);
        if(it==entries_.end()||it->second.state!=State::reserved)return false;
        erase(it);return true;
    }
    [[nodiscard]] bool retire(Ticket t) noexcept {
        auto it=find(t);
        if(it==entries_.end()||it->second.state!=State::live)return false;
        it->second.state=State::retiring;return true;
    }
    [[nodiscard]] bool release_destroyed(Ticket t) noexcept {
        auto it=find(t);
        if(it==entries_.end()||it->second.state!=State::retiring)return false;
        erase(it);return true;
    }
    [[nodiscard]] Envelope charged()const noexcept{return total_;}
    [[nodiscard]] std::size_t outstanding()const noexcept{return entries_.size();}
    [[nodiscard]] bool draining()const noexcept{return draining_;}
private:
    struct Entry {Envelope need;State state;};
    using Entries=std::map<std::uint64_t,Entry>;
    const std::shared_ptr<const void> identity_=std::make_shared<const std::uint8_t>(0);
    Entries entries_;
    Envelope total_{};
    std::uint64_t epoch_{},next_{};
    bool draining_{true},pressured_{};
    std::optional<Sample> sample_;
    std::optional<Clock::time_point> healthy_since_;
    [[nodiscard]] bool fits(Envelope need,const Sample& s)const noexcept {
        const auto room=[](Bytes a,Bytes r,Bytes used,Bytes n){
            return a>=r&&a-r>=used&&a-r-used>=n;
        };
        return room(s.available.ram,s.reserve.ram,total_.ram,need.ram)&&
               room(s.available.commit,s.reserve.commit,total_.commit,need.commit);
    }
    [[nodiscard]] bool healthy(const Sample& s)const noexcept{return s.audio_healthy&&fits({},s);}
    [[nodiscard]] bool admissible(Clock::time_point now)const noexcept {
        return epoch_&&!draining_&&!pressured_&&sample_&&now>=sample_->at&&
            now-sample_->at<=max_sample_age&&healthy(*sample_);
    }
    [[nodiscard]] Entries::iterator find(Ticket t) noexcept {
        return t.owner==identity_&&t.epoch==epoch_?entries_.find(t.sequence):entries_.end();
    }
    void erase(Entries::iterator it) noexcept {
        total_.ram-=it->second.need.ram;total_.commit-=it->second.need.commit;
        entries_.erase(it);
    }
};
} // namespace rgsml::app::offline
