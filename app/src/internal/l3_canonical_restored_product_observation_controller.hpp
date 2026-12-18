#pragma once
#include "l3_canonical_restored_product_measurement.hpp"
#include <chrono>
#include <future>

namespace rgsml::app::l3_automatch::canonical {
// Owner-side lifecycle for descriptive remeasurement. It never mutates the
// graph or invokes a physical audition. Only the exact published history
// render may enter the immutable worker.
class RestoredProductObservationController final {
public:
    using Controllers=ProductQtP2NativeAdmission::Controllers;
    using Fanout=ProductQtP2NativeAdmission::Fanout;
    enum class Phase {idle,awaiting_publication,measuring,measured,unavailable,cancelled};
    RestoredProductObservationController(Controllers product,const Fanout& fanout,
        const AuditionSourceSelector& selector,const GoldSelectionViewModel& gold):
        product_(product),fanout_(fanout),selector_(selector),gold_(gold){}
    ~RestoredProductObservationController(){if(stop_)stop_->store(true,std::memory_order_release);}
    [[nodiscard]] Phase phase()const noexcept{return phase_;}
    [[nodiscard]] bool busy()const noexcept{return phase_==Phase::awaiting_publication||worker_.valid();}
    [[nodiscard]] bool owns_history()const {
        return owner()&&source_&&source_->originals_match(selector_.prepared_realization_snapshot(),
            gold_.selection_revision())&&product_.upstream.chain.chain().revision()==revision_;
    }
    [[nodiscard]] bool journal_current()const {
        if(!owns_history())return false;
        const auto now=fanout_.current_owner_snapshot();
        return now&&project().can_change_private_canonical_history(!redo_,now->epoch);
    }
    [[nodiscard]] std::optional<RestoredProductMeasurementSource> source()const {
        return journal_current()?source_:std::nullopt;
    }
    [[nodiscard]] const RestoredProductObservation* observation()const {
        return phase_==Phase::measured&&result_&&witness_current() ? &*result_ : nullptr;
    }
    void clear(){
        if(!owner()||busy())return;
        source_.reset();prior_.reset();actual_.reset();result_.reset();stop_.reset();
        phase_=Phase::idle;epoch_=0U;revision_=0U;id_.reset();prior_id_.reset();
    }
    void begin(bool redo,std::optional<RestoredProductMeasurementSource> source,
        std::shared_ptr<const render::RenderResult> prior,std::optional<core::RealizationId> prior_id) {
        if(!owner()||busy())return;
        clear();
        source_=std::move(source);prior_=std::move(prior);prior_id_=prior_id;redo_=redo;
        revision_=product_.upstream.chain.chain().revision();
        if(!source_||!prior_||!prior_id_||!prior_id_->value||!owns_history()){
            unavailable();return;
        }
        phase_=Phase::awaiting_publication;
        started_=std::chrono::steady_clock::now();
    }
    void cancel(){
        if(!owner()||!busy())return;
        if(stop_)stop_->store(true,std::memory_order_release);
        result_.reset();prior_.reset();phase_=Phase::cancelled;
    }
    void poll(){
        if(!owner())return;
        using namespace std::chrono_literals;
        if(phase_==Phase::awaiting_publication){
            if(!owns_history()||std::chrono::steady_clock::now()-started_>180s){
                unavailable();return;
            }
            const auto publication=project().private_m12_audition_publication();
            if(publication==ProjectSessionViewModel::M12AuditionPublication::pending)return;
            if(publication!=ProjectSessionViewModel::M12AuditionPublication::ready||!journal_current()){
                unavailable();return;
            }
            actual_=selector_.processed_realization_snapshot();
            id_=selector_.processed_realization_id();
            const auto now=fanout_.current_owner_snapshot();
            epoch_=now?now->epoch:0U;
            if(!actual_||actual_==prior_||!id_||id_==prior_id_||!witness_current()){
                unavailable();return;
            }
            prior_.reset();prior_id_.reset();
            try{
                auto stop=std::make_shared<std::atomic<bool>>(false);
                auto task=std::async(std::launch::async,
                    [source=*source_,actual=actual_,id=*id_,epoch=epoch_,stop]{
                        return source.execute(actual,id,epoch,stop.get());
                    });
                stop_=std::move(stop);worker_=std::move(task);phase_=Phase::measuring;
            }catch(...){unavailable();}
            return;
        }
        if(worker_.valid()){
            if(phase_==Phase::measuring&&!witness_current()){
                stop_->store(true,std::memory_order_release);phase_=Phase::unavailable;
            }
            if(worker_.wait_for(0ms)!=std::future_status::ready)return;
            try{
                auto done=worker_.get();
                if(phase_!=Phase::measuring||stop_->load(std::memory_order_acquire)){
                    actual_.reset();return;
                }
                if(!done||!witness_current()||done->realization!=*id_||done->publication_epoch!=epoch_){
                    unavailable();return;
                }
                result_=std::move(done);phase_=Phase::measured;
            }catch(...){unavailable();}
            return;
        }
        if(phase_==Phase::measured&&!witness_current())unavailable();
        // Release original PCM and old definition authority when the actual
        // source, reference or ordinary revision has been superseded.
        if(source_&&!owns_history())clear();
    }
private:
    [[nodiscard]] ProjectSessionViewModel& project()const noexcept{return product_.upstream.project;}
    [[nodiscard]] bool owner()const noexcept{return QThread::currentThread()==project().thread();}
    [[nodiscard]] bool witness_current()const {
        if(!journal_current()||!actual_||!id_||!epoch_||
           selector_.processed_realization_snapshot()!=actual_||
           selector_.processed_realization_id()!=id_||
           project().private_m12_audition_publication()!=ProjectSessionViewModel::M12AuditionPublication::ready||
           !project().private_m21_processed_scope_current(actual_))return false;
        const auto now=fanout_.current_owner_snapshot();
        return now&&now->epoch==epoch_;
    }
    void unavailable(){
        result_.reset();actual_.reset();prior_.reset();phase_=Phase::unavailable;
    }
    Controllers product_;
    const Fanout& fanout_;
    const AuditionSourceSelector& selector_;
    const GoldSelectionViewModel& gold_;
    Phase phase_{Phase::idle};
    bool redo_{};
    std::uint64_t revision_{},epoch_{};
    std::optional<core::RealizationId> id_,prior_id_;
    std::shared_ptr<const render::RenderResult> actual_,prior_;
    std::optional<RestoredProductMeasurementSource> source_;
    std::optional<RestoredProductObservation> result_;
    std::shared_ptr<std::atomic<bool>> stop_;
    std::chrono::steady_clock::time_point started_{};
    std::future<std::optional<RestoredProductObservation>> worker_;
};
} // namespace rgsml::app::l3_automatch::canonical
