#pragma once
#include "rp_dc_persistence_recipe.hpp"
#include "rp_native_wav_decode.hpp"
#include <rgsml/platform/windows/windows_resource_reader.hpp>
#include <rgsml/core/uuid.hpp>

namespace rgsml::app::internal {
// Nonpublishing prospective SOURCE/PREPARED pair for an experimental
// project reopen. Owner captures metadata and reserves both buffers;
// the worker opens its own read-only handle and rechecks the envelope.
// No existing SourceSelection or selector state is mutated.
class RpDcReopenJob final {
public:
    using R=core::Result<RpDcReopenJob>;
    using Recipe=RpDcPersistenceRecipe;
    using Selector=AuditionSourceSelector;
    [[nodiscard]] static R capture(core::Uuid sourceId,const core::ResourceReference& resource,
        std::uint64_t prospectiveEpoch,const Recipe& recipe,core::FrameCount block)
    {
        if(sourceId.is_nil()||!resource.permissions().can_read()||!prospectiveEpoch||
           block.value()<=0||block.value()>4096)return fail("RP_REOPEN_REQUEST");
        auto file=platform::windows::WindowsResourceReader::open_read_only(resource);
        if(!file)return R::failure(*file.error());
        auto reader=audio::WavReader::open(std::move(*file.value()));
        if(!reader)return R::failure(*reader.error());
        const auto info=(*reader.value())->info();
        const auto scratch=(*reader.value())->read_payload_scratch_upper_bound(block);
        if(!scratch||info.audio_format()!=recipe.format()||info.frame_count().value()!=recipe.full().end().value())
            return fail("RP_REOPEN_NATIVE_GEOMETRY");
        const auto closed=(*reader.value())->close();
        if(!closed)return R::failure(*closed.error());
        return R::success(RpDcReopenJob{sourceId,resource,prospectiveEpoch,recipe,block,info.frame_count(),*scratch});
    }
    [[nodiscard]] Selector::RawAllocationRequest raw_allocation_request()const {
        return {resource_,epoch_,recipe_.format(),frames_,RpPcmPhase::before_source_decode,scratch_};
    }
    [[nodiscard]] Selector::RawAllocationRequest prepared_allocation_request()const {
        return {resource_,epoch_,recipe_.format(),frames_,RpPcmPhase::before_prepared_replacement,0};
    }
    class Staged final {
    public:
        [[nodiscard]] const std::shared_ptr<const audio::AudioBuffer>& raw()const noexcept{return raw_;}
        [[nodiscard]] const std::shared_ptr<const render::RenderResult>& prepared()const noexcept{return prepared_;}
        [[nodiscard]] bool matches(core::Uuid sourceId,const core::ResourceReference& resource,
            std::uint64_t prospectiveEpoch,const Recipe& recipe)const {
            return sourceId==sourceId_&&resource.permissions().can_read()&&
                resource.same_resource_identity(resource_)&&prospectiveEpoch==epoch_&&
                recipe.format()==recipe_.format()&&recipe.full()==recipe_.full()&&recipe.scope()==recipe_.scope()&&
                recipe.parameters()==recipe_.parameters()&&recipe.raw_digest()==recipe_.raw_digest()&&
                recipe.prepared_digest()==recipe_.prepared_digest();
        }
    private:
        friend class RpDcReopenJob;
        Staged(core::Uuid sourceId,core::ResourceReference resource,std::uint64_t epoch,Recipe recipe,
            std::shared_ptr<const audio::AudioBuffer> raw,std::shared_ptr<const render::RenderResult> prepared)
            :sourceId_(sourceId),resource_(std::move(resource)),epoch_(epoch),recipe_(std::move(recipe)),
             raw_(std::move(raw)),prepared_(std::move(prepared)){}
        core::Uuid sourceId_;
        core::ResourceReference resource_;
        std::uint64_t epoch_;
        Recipe recipe_;
        std::shared_ptr<const audio::AudioBuffer> raw_;
        std::shared_ptr<const render::RenderResult> prepared_;
    };
    [[nodiscard]] core::Result<Staged> materialize(const RpPcmLease& rawLease,const RpPcmLease& preparedLease,
        std::uint64_t chainRevision,const std::atomic<bool>* cancellation=nullptr)const {
        using Out=core::Result<Staged>;
        const auto refuse=[](const char* reason){return Out::failure(core::Error{core::ErrorCode::InvalidState,reason});};
        const auto cancelled=[&]{return cancellation&&cancellation->load(std::memory_order_acquire);};
        if(!rawLease||!preparedLease||rawLease==preparedLease||cancelled())
            return refuse("RP_REOPEN_RESERVATIONS_OR_CANCELLED");
        auto file=platform::windows::WindowsResourceReader::open_read_only(resource_);
        if(!file)return Out::failure(*file.error());
        auto reader=audio::WavReader::open(std::move(*file.value()));
        if(!reader)return Out::failure(*reader.error());
        const auto info=(*reader.value())->info();
        const auto scratch=(*reader.value())->read_payload_scratch_upper_bound(block_);
        if(!scratch||*scratch>scratch_||info.audio_format()!=recipe_.format()||info.frame_count()!=frames_)
            return refuse("RP_REOPEN_DECODE_ENVELOPE_CHANGED");
        auto raw=rp_decode_native_wav(**reader.value(),block_,cancellation);
        if(!raw)return Out::failure(*raw.error());
        auto prepared=recipe_.reconstruct_leased(raw.value()->view(),block_,chainRevision,preparedLease,cancellation);
        if(!prepared)return Out::failure(*prepared.error());
        if(cancelled())return refuse("RP_REOPEN_CANCELLED");
        auto retained=attach_rp_pcm_lease(std::move(*raw.value()),rawLease);
        return Out::success(Staged{sourceId_,resource_,epoch_,recipe_,std::move(retained),std::move(*prepared.value())});
    }
private:
    RpDcReopenJob(core::Uuid sourceId,core::ResourceReference resource,std::uint64_t epoch,
        Recipe recipe,core::FrameCount block,core::FrameCount frames,std::uint64_t scratch)
        :sourceId_(sourceId),resource_(std::move(resource)),epoch_(epoch),recipe_(std::move(recipe)),
         block_(block),frames_(frames),scratch_(scratch){}
    static R fail(const char* reason){return R::failure(core::Error{core::ErrorCode::InvalidArgument,reason});}
    core::Uuid sourceId_;
    core::ResourceReference resource_;
    std::uint64_t epoch_;
    Recipe recipe_;
    core::FrameCount block_,frames_;
    std::uint64_t scratch_;
};
} // namespace rgsml::app::internal
