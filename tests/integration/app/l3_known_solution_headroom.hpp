#pragma once
// A-H physical preflight only. No engine input, no Apply, no altered
// baseline or official reference. Native processing and TP observation.
#include "l3_known_solution_generator.hpp"
#include <rgsml/analysis/true_peak_measurement.hpp>

namespace rgsml::tests::known_solution {
[[nodiscard]] inline std::optional<std::vector<can::OrdinaryAddition>> headroom_graph(
    const QString& name,double attenuation,double recovery) {
    if((name!="peq"&&name!="dynamic-eq"&&name!="compressor"&&name!="stereo")||
       !(attenuation==0.0||attenuation==3.0||attenuation==4.0||attenuation==6.0)||
       !std::isfinite(recovery)||recovery<0.0||recovery>attenuation)return {};
    auto middle=case_additions(name);
    if(!middle||middle->size()!=1U)return {};
    auto& payload=middle->front().parameters;
    if(attenuation>0.0){
        if(const auto* comp=std::get_if<dsp::CompressorParameters>(&payload)){
            const auto shifted=dsp::CompressorParameters::create(comp->detector_mode(),
                comp->channel_link(),comp->threshold_dbfs()-attenuation,comp->ratio(),
                comp->knee_db(),comp->attack_ms(),comp->release_ms(),
                comp->rms_time_constant_ms(),comp->look_ahead_ms(),comp->mix_percent(),
                comp->makeup_gain_db());
            if(!shifted)return {};
            payload=*shifted.value();
        }else if(const auto* deq=std::get_if<dsp::DynamicEqParameters>(&payload)){
            std::vector<dsp::DynamicEqBandParameters> bands;
            for(const auto& band:deq->bands()){
                auto spec=band.spec();
                spec.control.threshold_dbfs-=attenuation;
                const auto shifted=dsp::DynamicEqBandParameters::create(spec);
                if(!shifted)return {};
                bands.push_back(*shifted.value());
            }
            const auto shifted=dsp::DynamicEqParameters::create(std::move(bands));
            if(!shifted)return {};
            payload=*shifted.value();
        }
    }
    const auto gainNode=[](const char* id,double db)->std::optional<can::OrdinaryAddition>{
        const auto uuid=core::Uuid::parse(id);
        const auto gain=dsp::GainParameters::create(db);
        if(!uuid||!gain)return {};
        const auto instance=dsp::ModuleInstanceId::from_uuid(*uuid.value());
        if(!instance)return {};
        return can::OrdinaryAddition{0U,*instance.value(),std::string(can::slot_types[0]),*gain.value()};
    };
    if(attenuation>0.0){
        const auto input=gainNode("e9400000-0000-4000-8000-000000000001",-attenuation);
        if(!input)return {};
        middle->insert(middle->begin(),*input);
    }
    if(recovery>0.0){
        const auto output=gainNode("e9400000-0000-4000-8000-000000000002",recovery);
        if(!output)return {};
        middle->push_back(*output);
    }
    return middle;
}
[[nodiscard]] inline std::optional<render::RenderResult> render_headroom_graph(
    const std::shared_ptr<const dsp::ModuleRegistry>& registry,const audio::AudioBuffer& prepared,
    const QString& name,double attenuation,double recovery) {
    auto additions=headroom_graph(name,attenuation,recovery);
    const auto empty=dsp::ProcessingChain::create(*registry,{dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    const auto block=core::FrameCount::create(4096);
    if(!additions||!empty||!block)return {};
    std::string refusal;
    const auto staged=can::stage_ordinary_additions(registry,*empty.value(),{},*additions,{},&refusal);
    if(!staged){
        qInfo("Headroom preflight graph refused: case=%s attenuation=%.1f recovery=%.17g reason=%s",
            qPrintable(name),attenuation,recovery,refusal.c_str());return {};
    }
    const auto request=render::RenderRequest::create(prepared.view(),prepared.view().absolute_range(),
        staged->chain,staged->bindings,*block.value());
    if(!request)return {};
    auto rendered=render::render_preview(*request.value(),*registry);
    if(!rendered)return {};
    return std::move(*rendered.value());
}
[[nodiscard]] inline std::optional<double> report_headroom_render(const QString& name,double attenuation,
    double recovery,const char* stage,const std::optional<render::RenderResult>& result) {
    const auto nan=std::numeric_limits<double>::quiet_NaN();
    std::optional<double> tp;
    double samplePeak=0.0;
    bool finite=bool(result);
    if(result){
        const auto view=result->view();
        for(std::size_t channel=0;channel<view.format().channel_count();++channel){
            const auto pcm=view.channel(channel);
            if(!pcm){finite=false;break;}
            for(double sample:*pcm.value()){
                if(!std::isfinite(sample)){finite=false;break;}
                samplePeak=(std::max)(samplePeak,std::abs(sample));
            }
        }
        if(finite&&samplePeak<=1.0){
            const auto peak=analysis::measure_true_peak_full_resource(result->buffer());
            if(peak)tp=peak.value()->global_db_tp();
        }
    }
    qInfo("Headroom preflight: case=%s attenuation=%.1f recovery=%.17g stage=%s rendered=%d legal_pcm=%d sample_peak=%.17g true_peak_db=%.17g",
        qPrintable(name),attenuation,recovery,stage,result?1:0,finite&&samplePeak<=1.0?1:0,
        finite?samplePeak:nan,tp.value_or(nan));
    if(result&&name=="compressor"){
        const auto& telemetry=result->compressor_telemetry_sidecar();
        std::uint64_t attenuated=0U;double reduction=0.0;
        if(telemetry&&telemetry->valid)
            for(const auto& lane:telemetry->channel_lanes)for(const auto& bucket:lane.buckets){
                if(!bucket.valid)continue;
                attenuated+=bucket.attenuated_frame_count;
                reduction=(std::max)(reduction,std::abs(bucket.peak_reduction_db));
            }
        qInfo("Headroom compressor: attenuation=%.1f stage=%s telemetry=%d attenuated_frames=%llu peak_reduction_db=%.17g",
            attenuation,stage,telemetry&&telemetry->valid?1:0,
            static_cast<unsigned long long>(attenuated),reduction);
    }
    return tp;
}
[[nodiscard]] inline bool headroom_preflight(const QString& source,std::uint32_t expectedRate) {
    const auto prepared=decode(source);
    if(!prepared||prepared->view().format().sample_rate().value()!=expectedRate||
       !legal_pcm(prepared->view()))return false;
    auto reg=dsp::ModuleRegistry::create_dsp_package_v1();
    if(!reg)return false;
    auto dynamic=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*reg.value()));
    if(!dynamic)return false;
    const auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*dynamic.value()));
    const auto sourcePeak=analysis::measure_true_peak_full_resource(*prepared);
    if(!sourcePeak||!sourcePeak.value()->global_db_tp())return false;
    qInfo("Headroom preflight source: pcm=%s true_peak_db=%.17g ceiling_db=0",
        qPrintable(app::internal::native_pcm_sha256(prepared->view())),*sourcePeak.value()->global_db_tp());
    for(const auto& name:{QStringLiteral("peq"),QStringLiteral("dynamic-eq"),QStringLiteral("compressor")}){
        for(const double h:{0.0,3.0,4.0,6.0}){
            const auto prefix=render_headroom_graph(registry,*prepared,name,h,0.0);
            const auto peak=report_headroom_render(name,h,0.0,"before_recovery",prefix);
            if(h==0.0)continue;
            const auto restored=render_headroom_graph(registry,*prepared,name,h,h);
            (void)report_headroom_render(name,h,h,"full_recovery",restored);
            if(!peak||!std::isfinite(*peak)){
                qInfo("Headroom bounded recovery unavailable: case=%s attenuation=%.1f",qPrintable(name),h);
                continue;
            }
            // Existing headroom scheduling reserve, not a new Product ceiling.
            const double bounded=(std::clamp)(-*peak-0.1,0.0,h);
            const auto recovered=render_headroom_graph(registry,*prepared,name,h,bounded);
            (void)report_headroom_render(name,h,bounded,"bounded_recovery",recovered);
        }
    }
    qInfo("Headroom preflight complete: cases=3 conditions=4 diagnostic_only=1");
    return true;
}
} // namespace rgsml::tests::known_solution
