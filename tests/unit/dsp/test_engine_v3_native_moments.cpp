#include "../render/render_test_support.hpp"
#include "engine_v3/gain_moment_prediction.hpp"
#include "engine_v3/ms_moment_prediction.hpp"
#include "engine_v3/native_spectral_transfer.hpp"
#include "engine_v3/dynamic_control_prediction.hpp"
#include "engine_v3/finite_window_prediction.hpp"
#include "engine_v3/native_binding_ledger.hpp"
#include <QDebug>
#include <rgsml/dsp/compressor_module.hpp>
#include <rgsml/dsp/dynamic_eq_module.hpp>
#include <rgsml/dsp/transient_shaper_module.hpp>
#include <rgsml/dsp/parametric_eq_module.hpp>
#include <rgsml/dsp/multiband_eq_module.hpp>
#include <numbers>
#include <string>
#include <memory>
#include <utility>
#include <vector>

#include <rgsml/dsp/gain_module.hpp>
#include <rgsml/dsp/gain_parameters.hpp>
#include <rgsml/dsp/module_registry.hpp>
#include <rgsml/dsp/stereo_ms_module.hpp>
#include <QtTest/QTest>
#include <array>
#include <cmath>
#include <span>

namespace rgsml::tests {
namespace {
namespace v3 = rgsml::app::l3_automatch::engine_v3;
using namespace rgsml::dsp;
using namespace render_support;

constexpr std::array<std::int64_t,6> rates{44100,48000,88200,96000,176400,192000};
constexpr std::array<double,8> left{0.25,-0.5,0.125,-0.2,0.4,0.0,-0.1,0.23};
constexpr std::array<double,8> right{0.1,-0.2,-0.25,0.05,0.2,0.3,-0.15,0.1};

bool near(double a,double b) {
    return std::abs(a-b) <= 2e-13*(1.0+std::max(std::abs(a),std::abs(b)));
}

v3::ScalarMoments measure_scalar(std::span<const double> pcm) {
    long double sum=0.0L;
    double peak=0.0;
    for(double x:pcm) {
        sum+=static_cast<long double>(x)*static_cast<long double>(x);
        peak=std::max(peak,std::abs(x));
    }
    return {static_cast<double>(sum/static_cast<long double>(pcm.size())),peak};
}

v3::StereoMoments measure_ms(std::span<const double> l,std::span<const double> r) {
    long double m2=0.0L,s2=0.0L,ms=0.0L,l2=0.0L,r2=0.0L,lr=0.0L;
    const long double scale=1.0L/std::sqrt(2.0L);
    for(std::size_t i=0;i<l.size();++i) {
        const long double x=l[i],y=r[i];
        const long double m=(x+y)*scale,s=(x-y)*scale;
        m2+=m*m;s2+=s*s;ms+=m*s;l2+=x*x;r2+=y*y;lr+=x*y;
    }
    const long double n=static_cast<long double>(l.size());
    return {{static_cast<double>(m2/n),static_cast<double>(s2/n),
             static_cast<double>(ms/n)},static_cast<double>(l2/n),
            static_cast<double>(r2/n),static_cast<double>(lr/n)};
}

class EngineV3NativeMomentsTest final : public QObject {
    Q_OBJECT
private slots:
    void gainSixRates();
    void stereoBroadbandSixRates();
    void eqComplexSixRates();
    void crossoverComplexSixRates();
    void compressorControlSixRates();
    void dynamicEqControlSixRates();
    void transientControlSixRates();
    void finiteWindowChainResidualSixRates();
    void coupledGainTransientCompressorSixRates();
    void nativeBindingLedger();
};

void EngineV3NativeMomentsTest::gainSixRates() {
    auto reg=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(reg);
    const auto descriptor=reg.value()->find_descriptor("rgsml.dsp.gain");
    QVERIFY(descriptor);
    for(auto rate:rates)
        for(auto layout:{audio::ChannelLayout::MONO_C,audio::ChannelLayout::STEREO_LR})
            for(double db:{-24.0,-12.0,0.0,6.0,24.0}) {
                const auto fmt=format(layout,rate);
                auto input=make_buffer(fmt,17,left,right);
                auto output=make_buffer(fmt,17,left,right);
                QVERIFY(input);QVERIFY(output);
                auto params=GainParameters::create(db);
                QVERIFY(params);
                auto module=GainModule::create(descriptor.value()->get(),*params.value());
                QVERIFY(module);
                const DspProcessSpec spec{fmt,audio::FrameDomainId::SOURCE_PROCESSING_RATE,
                                          frame_count(8)};
                QVERIFY((*module.value())->prepare(spec));
                QVERIFY((*module.value())->process(input.value()->view(),output.value()->mutable_view(),
                                                    DspProcessContext{frame_range(17,25),true,true}));
                for(std::size_t ch=0;ch<fmt.channel_count();++ch) {
                    const auto src=*input.value()->view().channel(ch).value();
                    const auto dst=*output.value()->view().channel(ch).value();
                    const auto p=v3::predict_gain_moments(measure_scalar(src),db);
                    QVERIFY(p.moments.has_value());
                    QVERIFY(p.refusal==v3::Refusal::none);
                    const auto o=measure_scalar(dst);
                    QVERIFY(near(p.moments->mean_square,o.mean_square));
                    QVERIFY(near(p.moments->sample_peak,o.sample_peak));
                }
            }
}

void EngineV3NativeMomentsTest::stereoBroadbandSixRates() {
    auto reg=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(reg);
    const auto descriptor=reg.value()->find_descriptor("rgsml.dsp.stereo-ms");
    QVERIFY(descriptor);
    for(auto rate:rates)
        for(double gm:{-12.0,0.0,12.0})
            for(double gs:{-24.0,0.0,12.0})
                for(bool mute:{false,true}) {
                    const auto fmt=format(audio::ChannelLayout::STEREO_LR,rate);
                    auto input=make_buffer(fmt,17,left,right);
                    auto output=make_buffer(fmt,17,left,right);
                    QVERIFY(input);QVERIFY(output);
                    const auto mode=mute?MonoBassMode::LR24:MonoBassMode::OFF;
                    auto params=StereoMsParameters::create(gm,gs,mute,mode,120.0,0.0);
                    QVERIFY(params);
                    auto module=StereoMsModule::create(descriptor.value()->get(),*params.value());
                    QVERIFY(module);
                    const DspProcessSpec spec{fmt,audio::FrameDomainId::SOURCE_PROCESSING_RATE,
                                              frame_count(8)};
                    QVERIFY((*module.value())->prepare(spec));
                    QVERIFY((*module.value())->process(input.value()->view(),output.value()->mutable_view(),
                                                        DspProcessContext{frame_range(17,25),true,true}));
                    const auto inL=*input.value()->view().channel(0).value();
                    const auto inR=*input.value()->view().channel(1).value();
                    const auto outL=*output.value()->view().channel(0).value();
                    const auto outR=*output.value()->view().channel(1).value();
                    const auto p=v3::predict_broadband_ms_moments(measure_ms(inL,inR).ms,gm,gs,
                                                                 mute,mode!=MonoBassMode::OFF,2U);
                    QVERIFY(p.moments.has_value());
                    QVERIFY(p.refusal==v3::Refusal::none);
                    const auto o=measure_ms(outL,outR);
                    QVERIFY(near(p.moments->ms.mid_square,o.ms.mid_square));
                    QVERIFY(near(p.moments->ms.side_square,o.ms.side_square));
                    QVERIFY(near(p.moments->ms.mid_side_cross,o.ms.mid_side_cross));
                    QVERIFY(near(p.moments->left_square,o.left_square));
                    QVERIFY(near(p.moments->right_square,o.right_square));
                    QVERIFY(near(p.moments->left_right_cross,o.left_right_cross));
                    if(mute) QVERIFY(o.ms.side_square==0.0);
                }
}


constexpr std::size_t tone_frames=65536U;
constexpr std::size_t tone_window=4096U;

// Measure the actual native output by quadrature projection over the final
// complete periods. Compare complex phasors, not just output magnitude.
// Fixture tolerance is predeclared, not a production or musical threshold.
void verify_tone(IModule& module,const audio::AudioFormat& fmt,
                 std::size_t period,const v3::Transfer2& transfer) {
    const double omega=2.0*std::numbers::pi_v<double>/static_cast<double>(period);
    std::vector<double> l(tone_frames),r(tone_frames);
    for(std::size_t i=0;i<tone_frames;++i){
        const double a=omega*static_cast<double>(i%period);
        l[i]=0.22*std::cos(a)+0.13*std::sin(a);
        r[i]=-0.11*std::cos(a)+0.19*std::sin(a);
    }
    auto input=make_buffer(fmt,0,l,r),output=make_buffer(fmt,0,l,r);
    QVERIFY(input);QVERIFY(output);
    const DspProcessSpec spec{fmt,audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        frame_count(static_cast<std::int64_t>(tone_frames))};
    const auto req=module.runtime_requirements(spec);
    QVERIFY(req);
    QVERIFY(req.value()->pre_context_frames.value()<=
        static_cast<std::int64_t>(tone_frames-tone_window));
    QVERIFY(module.prepare(spec));
    QVERIFY(module.process(input.value()->view(),output.value()->mutable_view(),
        DspProcessContext{frame_range(0,static_cast<std::int64_t>(tone_frames)),true,true}));
    const auto project=[&](std::span<const double> pcm){
        v3::Complex sum{};
        for(std::size_t i=tone_frames-tone_window;i<tone_frames;++i)
            sum+=pcm[i]*std::polar(1.0,-omega*static_cast<double>(i%period));
        return sum*(2.0/static_cast<double>(tone_window));
    };
    const auto p=v3::apply_transfer(transfer,{project(l),project(r)});
    QVERIFY(p.has_value());
    const auto actual_l=project(*output.value()->view().channel(0).value());
    const auto actual_r=project(*output.value()->view().channel(1).value());
    QVERIFY(std::abs(p->left-actual_l)<2e-8);
    QVERIFY(std::abs(p->right-actual_r)<2e-8);
    const auto c=v3::propagate_spectrum(transfer,{std::norm(project(l)),std::norm(project(r)),
                                                project(l)*std::conj(project(r))});
    QVERIFY(c.has_value());
    QVERIFY(std::abs(c->left_power-std::norm(actual_l))<2e-8);
    QVERIFY(std::abs(c->right_power-std::norm(actual_r))<2e-8);
    QVERIFY(std::abs(c->lr-actual_l*std::conj(actual_r))<2e-8);
}

void EngineV3NativeMomentsTest::eqComplexSixRates(){
    auto registry=ModuleRegistry::create_dsp_package_v1();
    QVERIFY(registry);
    const auto peq_desc=registry.value()->find_descriptor("rgsml.dsp.parametric-eq");
    QVERIFY(peq_desc);
    const auto descriptor=ModuleDescriptor::create(ModuleDescriptorSpec{
        .type_id="rgsml.dsp.multiband-eq",
        .display_name_key="rgsml.dsp.multiband-eq.name",
        .categories={ModuleCategory::FILTER_EQ},
        .allowed_stages={ProcessingStage::MASTER},
        .allowed_segments={ChainSegment::MANUAL},
        .duplicable=true,
        .bypassable=true,
        .placement_class=PlacementClass::INLINE_CHAIN,
        .terminal_slot=std::nullopt,
        .must_precede={},
        .must_follow={},
        .recommended_before={},
        .recommended_after={},
        .must_be_last=false,
        .single_active_instance=false,
        .algorithm_version="1.0.0",
        .parameter_schema_id="rgsml.dsp.multiband-eq.parameters/1.0.0"});

    QVERIFY(descriptor);
    constexpr std::array<EqRouting,5> routes{EqRouting::LEFT,EqRouting::SIDE,
        EqRouting::RIGHT,EqRouting::MID,EqRouting::STEREO};
    for(auto rate:rates){
        const auto fmt=format(audio::ChannelLayout::STEREO_LR,rate);
        const auto sr=fmt.sample_rate();
        const double hz=static_cast<double>(rate)/64.0;
        std::vector<EqBandParameters> bands;
        constexpr char hex[]="0123456789abcdef";
        for(std::size_t i=0;i<32U;++i){
            std::string id="10000000-0000-0000-0000-000000000000";
            id[id.size()-2U]=hex[(i+1U)/16U];id.back()=hex[(i+1U)%16U];
            const auto uuid=core::Uuid::parse(id);QVERIFY(uuid);
            const auto band=EqBandParameters::create(*uuid.value(),i!=4U,
                EqFilterType::BELL,routes[i%routes.size()],
                BellPayload{hz*(0.8+0.02*static_cast<double>(i)),
                    i%2U==0U?0.7:-0.4,0.8});
            QVERIFY(band);bands.push_back(*band.value());
        }
        const auto peq=ParametricEqParameters::create(
            std::vector<EqBandParameters>(bands.begin(),bands.begin()+6));
        QVERIFY(peq);
        const auto h=v3::eq_transfer_at(*peq.value(),hz,sr);
        QVERIFY(h.has_value());
        QVERIFY(!v3::eq_transfer_at(*peq.value(),0.46*static_cast<double>(rate),sr));
        auto pm=ParametricEqModule::create(peq_desc.value()->get(),*peq.value());
        QVERIFY(pm);verify_tone(**pm.value(),fmt,64U,*h);
        const auto mbeq=MultiBandEqParameters::create(bands);QVERIFY(mbeq);
        const auto mh=v3::eq_transfer_at(*mbeq.value(),hz,sr);QVERIFY(mh.has_value());
        auto mm=MultiBandEqModule::create(*descriptor.value(),*mbeq.value());
        QVERIFY(mm);verify_tone(**mm.value(),fmt,64U,*mh);
    }
}

void EngineV3NativeMomentsTest::crossoverComplexSixRates(){
    auto registry=ModuleRegistry::create_dsp_package_v1();QVERIFY(registry);
    const auto descriptor=registry.value()->find_descriptor("rgsml.dsp.stereo-ms");
    QVERIFY(descriptor);
    for(auto rate:rates){
        const auto fmt=format(audio::ChannelLayout::STEREO_LR,rate);
        for(auto mode:{MonoBassMode::LR12,MonoBassMode::LR24})
            for(double beta:{0.0,50.0,100.0}){
                const auto params=StereoMsParameters::create(-2.0,3.0,false,mode,120.0,beta);
                QVERIFY(params);
                const auto h=v3::stereo_ms_transfer_at(*params.value(),
                    static_cast<double>(rate)/512.0,fmt.sample_rate());
                QVERIFY(h.has_value());
                auto module=StereoMsModule::create(descriptor.value()->get(),*params.value());
                QVERIFY(module);verify_tone(**module.value(),fmt,512U,*h);
            }
    }
}


constexpr std::size_t dynamic_frames=1024U;
std::vector<double> dynamic_signal(bool right_channel){
    std::vector<double> x(dynamic_frames);
    for(std::size_t i=0;i<x.size();++i){
        const auto t=static_cast<double>(i);
        const double amplitude=i<128U?0.0:i<512U?0.8:i<768U?0.05:0.4;
        x[i]=amplitude*(right_channel?0.57*std::cos(0.13*t):std::sin(0.081*t));
    }
    return x;
}
bool control_near(double a,double b){
    return std::abs(a-b)<=1e-10*(1.0+std::max(std::abs(a),std::abs(b)));
}

void EngineV3NativeMomentsTest::compressorControlSixRates(){
    const auto registry=ModuleRegistry::create_dsp_package_v1();QVERIFY(registry);
    const auto desc=registry.value()->find_descriptor("rgsml.dsp.compressor");QVERIFY(desc);
    const auto l=dynamic_signal(false),r=dynamic_signal(true);
    for(auto rate:rates)
        for(auto mode:{CompressorDetectorMode::PEAK,CompressorDetectorMode::RMS})
            for(auto link:{CompressorChannelLink::LINKED_MAX,CompressorChannelLink::LINKED_MEAN,
                           CompressorChannelLink::DUAL_MONO}){
                const auto fmt=format(audio::ChannelLayout::STEREO_LR,rate);
                const auto fs=static_cast<std::uint32_t>(rate);
                const auto params=CompressorParameters::create(mode,link,-18.0,4.0,6.0,
                    0.3,25.0,1.0,0.0,65.0,2.0);
                QVERIFY(params);
                auto module=CompressorModule::create(desc.value()->get(),*params.value());
                QVERIFY(module);
                auto input=make_buffer(fmt,0,l,r),output=make_buffer(fmt,0,l,r);
                QVERIFY(input);QVERIFY(output);
                const auto n=static_cast<std::int64_t>(dynamic_frames);
                const DspProcessSpec spec{fmt,audio::FrameDomainId::SOURCE_PROCESSING_RATE,frame_count(n)};
                QVERIFY((*module.value())->prepare(spec));
                auto trace=(*module.value())->process_diagnostic_traces(input.value()->view(),
                    output.value()->mutable_view(),DspProcessContext{frame_range(0,n),true,true});
                QVERIFY(trace);QCOMPARE(trace.value()->size(),dynamic_frames);
                const v3::CompressorCurve curve{-18.0,4.0,6.0,{0.3,25.0}};
                const auto kind=link==CompressorChannelLink::LINKED_MAX?v3::DetectorLink::maximum:
                    link==CompressorChannelLink::LINKED_MEAN?v3::DetectorLink::power_mean:
                        v3::DetectorLink::dual_mono;
                std::array<double,2> power{},reduction{};
                for(std::size_t i=0;i<dynamic_frames;++i){
                    const std::array<double,2> samples{l[i],r[i]};
                    std::array<double,2> magnitude{std::abs(l[i]),std::abs(r[i])};
                    if(mode==CompressorDetectorMode::RMS)
                        for(std::size_t ch=0;ch<2U;++ch){
                            const auto d=v3::compressor_rms_step(samples[ch],power[ch],1.0,fs);
                            QVERIFY(d.has_value());power[ch]=d->power;magnitude[ch]=d->magnitude;
                        }
                    const auto linked=v3::link_magnitudes(magnitude,2U,kind);QVERIFY(linked.has_value());
                    const auto& obs=(*trace.value())[i];
                    QVERIFY(control_near(magnitude[0],obs.detector_magnitude_ch0));
                    QVERIFY(control_near(magnitude[1],obs.detector_magnitude_ch1));
                    QVERIFY(control_near((*linked)[0],obs.linked_detector_ch0));
                    QVERIFY(control_near((*linked)[1],obs.linked_detector_ch1));
                    for(std::size_t ch=0;ch<2U;++ch){
                        const auto target=v3::compressor_target((*linked)[ch],curve);QVERIFY(target.has_value());
                        const auto next=v3::held_reduction(reduction[ch],*target,curve.ballistics,fs,1U);
                        QVERIFY(next.has_value());reduction[ch]=*next;
                        const auto gain=v3::compressor_mix_gain(*next,65.0,2.0);QVERIFY(gain.has_value());
                        QVERIFY(control_near(*target,ch==0U?obs.target_reduction_db_ch0:obs.target_reduction_db_ch1));
                        QVERIFY(control_near(*next,ch==0U?obs.smoothed_reduction_db_ch0:obs.smoothed_reduction_db_ch1));
                        const auto pcm=*output.value()->view().channel(ch).value();
                        QVERIFY(control_near(samples[ch]*(*gain),pcm[i]));
                    }
                }
            }
}
struct DeqSink final:dsp::internal::IC01ActivitySink{
    std::array<dsp::internal::C01FrameActivitySample,dynamic_frames> data{};
    bool received{};
    void on_successful_block(std::uint64_t first,
        std::span<const dsp::internal::C01FrameActivitySample> observed)noexcept override{
        if(first!=0U||received||observed.size()!=data.size())return;
        std::copy(observed.begin(),observed.end(),data.begin());received=true;
    }
};
void EngineV3NativeMomentsTest::dynamicEqControlSixRates(){
    ModuleDescriptorSpec ds{};
    ds.type_id="rgsml.dsp.dynamic-eq";ds.display_name_key="rgsml.dsp.dynamic-eq.display-name";
    ds.categories={ModuleCategory::FILTER_EQ};
    ds.allowed_stages={ProcessingStage::RESTORE_PREP,ProcessingStage::MASTER};
    ds.allowed_segments={ChainSegment::MANUAL,ChainSegment::DNA_LINKED,ChainSegment::REF_LINKED};
    ds.duplicable=true;ds.bypassable=true;ds.placement_class=PlacementClass::INLINE_CHAIN;
    ds.algorithm_version="1.0.0";ds.parameter_schema_id="rgsml.dsp.dynamic-eq.parameters/1.0.0";
    const auto desc=ModuleDescriptor::create(std::move(ds));QVERIFY(desc);
    const auto uuid=core::Uuid::parse("11111111-1111-4111-8111-111111111111");QVERIFY(uuid);
    const auto l=dynamic_signal(false),r=dynamic_signal(true);
    for(auto rate:rates)
        for(auto range:{-6.0,6.0}){
            DynamicEqBandSpec bs;
            bs.band_id=*uuid.value();bs.control={1.0,range,-45.0,4.0,1.0,0.3,25.0};
            const auto band=DynamicEqBandParameters::create(bs);QVERIFY(band);
            const auto params=DynamicEqParameters::create({*band.value()});QVERIFY(params);
            auto module=DynamicEqModule::create(*desc.value(),*params.value());QVERIFY(module);
            // Heap allocation keeps the large fixed observation storage off
            // the Windows test-thread stack. Callback itself is allocation-free.
            auto sink=std::make_unique<DeqSink>();
            QVERIFY((*module.value())->set_activity_sink(sink.get()));
            const auto fmt=format(audio::ChannelLayout::STEREO_LR,rate);
            auto input=make_buffer(fmt,0,l,r),output=make_buffer(fmt,0,l,r);
            QVERIFY(input);QVERIFY(output);
            const auto n=static_cast<std::int64_t>(dynamic_frames);
            const DspProcessSpec spec{fmt,audio::FrameDomainId::SOURCE_PROCESSING_RATE,frame_count(n)};
            QVERIFY((*module.value())->prepare(spec));
            QVERIFY((*module.value())->process(input.value()->view(),output.value()->mutable_view(),
                DspProcessContext{frame_range(0,n),true,true}));
            QVERIFY(sink->received);
            const v3::DynamicEqCurve curve{1.0,range,-45.0,4.0,{0.3,25.0}};
            double previous=0.0;
            bool nonzero=false;
            for(const auto& f:sink->data){
                QCOMPARE(f.band_count,std::size_t{1});
                const auto& obs=f.bands[0];
                // Conditional on measured linked power. Not a validation of
                // a predicted DEQ detector or time-varying filter output.
                const auto p=v3::dynamic_eq_held_power(obs.linked_power,previous,curve,
                    static_cast<std::uint32_t>(rate),1U);QVERIFY(p.has_value());
                previous=p->next_magnitude_db;
                QVERIFY(control_near(p->target_magnitude_db,obs.unsigned_target_db));
                QVERIFY(control_near(p->effective_gain_db,obs.effective_gain_db));
                QVERIFY(control_near(previous,std::abs(obs.applied_dynamic_gain_db)));
                nonzero=nonzero||previous>0.0;
            }
            QVERIFY(nonzero);
            QVERIFY((*module.value())->set_activity_sink(nullptr));
        }
}
void EngineV3NativeMomentsTest::transientControlSixRates(){
    const auto reg=ModuleRegistry::create_dsp_package_v1();QVERIFY(reg);
    const auto desc=reg.value()->find_descriptor("rgsml.dsp.transient-shaper");QVERIFY(desc);
    const auto l=dynamic_signal(false),r=dynamic_signal(true);
    for(auto rate:rates){
        const auto params=TransientShaperParameters::create(8.0,-4.0);QVERIFY(params);
        auto module=TransientShaperModule::create(desc.value()->get(),*params.value());QVERIFY(module);
        const auto fmt=format(audio::ChannelLayout::STEREO_LR,rate);
        auto input=make_buffer(fmt,0,l,r),output=make_buffer(fmt,0,l,r);QVERIFY(input);QVERIFY(output);
        const auto n=static_cast<std::int64_t>(dynamic_frames);
        const DspProcessSpec spec{fmt,audio::FrameDomainId::SOURCE_PROCESSING_RATE,frame_count(n)};
        QVERIFY((*module.value())->prepare(spec));
        QVERIFY((*module.value())->process(input.value()->view(),output.value()->mutable_view(),
            DspProcessContext{frame_range(0,n),true,true}));
        v3::TransientState state{};
        const auto out_l=*output.value()->view().channel(0).value();
        const auto out_r=*output.value()->view().channel(1).value();
        for(std::size_t i=0;i<dynamic_frames;++i){
            const auto p=v3::transient_control_step(std::max(std::abs(l[i]),std::abs(r[i])),
                state,8.0,-4.0,static_cast<std::uint32_t>(rate));
            QVERIFY(p.has_value());state=p->state;
            QVERIFY(control_near(p->linear_gain*l[i],out_l[i]));
            QVERIFY(control_near(p->linear_gain*r[i],out_r[i]));
        }
    }
}


void EngineV3NativeMomentsTest::finiteWindowChainResidualSixRates(){
    const auto registry=ModuleRegistry::create_dsp_package_v1();QVERIFY(registry);
    const auto ed=registry.value()->find_descriptor("rgsml.dsp.parametric-eq");QVERIFY(ed);
    const auto sd=registry.value()->find_descriptor("rgsml.dsp.stereo-ms");QVERIFY(sd);
    const auto u1=core::Uuid::parse("11111111-1111-4111-8111-111111111111");
    const auto u2=core::Uuid::parse("22222222-2222-4222-8222-222222222222");
    QVERIFY(u1&&u2);
    constexpr std::size_t n=8192U;
    for(auto rate:rates){
        const auto fmt=format(audio::ChannelLayout::STEREO_LR,rate);
        const auto fs=static_cast<std::uint32_t>(rate);
        const auto b1=EqBandParameters::create(*u1.value(),true,EqFilterType::BELL,
            EqRouting::LEFT,BellPayload{static_cast<double>(rate)/128.0,12.0,8.0});
        const auto b2=EqBandParameters::create(*u2.value(),true,EqFilterType::BELL,
            EqRouting::SIDE,BellPayload{static_cast<double>(rate)/32.0,-9.0,4.0});
        QVERIFY(b1&&b2);
        const auto eq=ParametricEqParameters::create({*b1.value(),*b2.value()});QVERIFY(eq);
        const auto stereo=StereoMsParameters::create(-2.0,5.0,false,MonoBassMode::LR24,120.0,25.0);
        QVERIFY(stereo);
        for(unsigned fixture:{0U,1U}){
            std::vector<double> l(n),r(n);
            for(std::size_t i=0;i<n;++i){
                const auto t=static_cast<double>(i);
                const double envelope=fixture==0U?1.0:
                    (i<256U?0.0:i<1024U?0.8:i<4096U?0.03:0.4);
                l[i]=envelope*(0.2*std::sin(0.048*t)+0.13*std::cos(0.19*t));
                r[i]=envelope*(0.17*std::cos(0.051*t)-0.07*std::sin(0.21*t));
            }
            if(fixture==1U){l[255]=0.7;r[1023]=-0.5;}
            auto in=make_buffer(fmt,0,l,r),mid=make_buffer(fmt,0,l,r),out=make_buffer(fmt,0,l,r);
            QVERIFY(in&&mid&&out);
            auto first=ParametricEqModule::create(ed.value()->get(),*eq.value());
            auto second=StereoMsModule::create(sd.value()->get(),*stereo.value());
            QVERIFY(first&&second);
            const auto count=static_cast<std::int64_t>(n);
            const DspProcessSpec spec{fmt,audio::FrameDomainId::SOURCE_PROCESSING_RATE,frame_count(count)};
            QVERIFY((*first.value())->prepare(spec));QVERIFY((*second.value())->prepare(spec));
            const DspProcessContext ctx{frame_range(0,count),true,true};
            QVERIFY((*first.value())->process(in.value()->view(),mid.value()->mutable_view(),ctx));
            QVERIFY((*second.value())->process(mid.value()->view(),out.value()->mutable_view(),ctx));
            const auto ml=*mid.value()->view().channel(0).value(),mr=*mid.value()->view().channel(1).value();
            const auto ol=*out.value()->view().channel(0).value(),orr=*out.value()->view().channel(1).value();
            for(auto window:{v3::AnalysisWindow::rectangular,v3::AnalysisWindow::periodic_hann})
                for(std::size_t length:{256U,1024U}){
                    double first_error=0.0,second_error=0.0,chain_error=0.0,chain_max=0.0;
                    std::size_t samples=0U;
                    for(std::size_t offset:{0U,256U,3072U,6144U})
                        for(std::size_t bin:{2U,5U,8U,16U}){
                            const v3::WindowBin grid{fs,length,bin,window};
                            const auto a=v3::window_phasor(grid,std::span<const double>(l).subspan(offset,length),
                                std::span<const double>(r).subspan(offset,length));
                            const auto b=v3::window_phasor(grid,ml.subspan(offset,length),mr.subspan(offset,length));
                            const auto c=v3::window_phasor(grid,ol.subspan(offset,length),orr.subspan(offset,length));
                            QVERIFY(a&&b&&c);
                            const auto h1=v3::eq_transfer_at(*eq.value(),grid.frequency_hz(),fmt.sample_rate());
                            const auto h2=v3::stereo_ms_transfer_at(*stereo.value(),grid.frequency_hz(),fmt.sample_rate());
                            QVERIFY(h1&&h2);
                            const auto total=v3::compose(*h2,*h1);QVERIFY(total);
                            const auto p1=v3::predict_window_bin(grid,*h1,*a);
                            const auto p2=v3::predict_window_bin(grid,*h2,*b);
                            const auto pc=v3::predict_window_bin(grid,*total,*a);
                            QVERIFY(p1&&p2&&pc);
                            const auto e1=v3::window_residual(*p1,grid,*b);
                            const auto e2=v3::window_residual(*p2,grid,*c);
                            const auto ec=v3::window_residual(*pc,grid,*c);
                            QVERIFY(e1&&e2&&ec);
                            first_error+=std::abs(e1->actual_total-e1->predicted_total);
                            second_error+=std::abs(e2->actual_total-e2->predicted_total);
                            const double err=std::abs(ec->actual_total-ec->predicted_total);
                            chain_error+=err;chain_max=std::max(chain_max,err);
                            ++samples;
                        }
                    QCOMPARE(samples,std::size_t{16});
                    QVERIFY(std::isfinite(chain_error)&&std::isfinite(first_error)&&std::isfinite(second_error));
                    // Require actual nonzero residual, NOT any arbitrary acceptance ceiling.
                    QVERIFY(chain_max>1e-12);
                    qInfo().nospace()<<"V3_WINDOW_RESIDUAL rate="<<rate<<" fixture="<<fixture
                        <<" window="<<static_cast<unsigned>(window)<<" length="<<length
                        <<" observations="<<samples<<" eq_mae="<<first_error/static_cast<double>(samples)
                        <<" ms_conditional_mae="<<second_error/static_cast<double>(samples)
                        <<" chain_mae="<<chain_error/static_cast<double>(samples)
                        <<" chain_max="<<chain_max;
                }
        }
    }
}


void EngineV3NativeMomentsTest::coupledGainTransientCompressorSixRates(){
    const auto reg=ModuleRegistry::create_dsp_package_v1();QVERIFY(reg);
    const auto gd=reg.value()->find_descriptor("rgsml.dsp.gain");
    const auto td=reg.value()->find_descriptor("rgsml.dsp.transient-shaper");
    const auto cd=reg.value()->find_descriptor("rgsml.dsp.compressor");QVERIFY(gd&&td&&cd);
    const auto l=dynamic_signal(false),r=dynamic_signal(true);
    for(auto rate:rates)
        for(double gain_db:{0.0,-6.0})
            for(bool translate:{false,true}){
                const double threshold=-18.0+(translate?gain_db:0.0);
                const auto gp=GainParameters::create(gain_db);QVERIFY(gp);
                const auto tp=TransientShaperParameters::create(-5.0,2.0);QVERIFY(tp);
                const auto cp=CompressorParameters::create(CompressorDetectorMode::PEAK,
                    CompressorChannelLink::LINKED_MAX,threshold,4.0,6.0,0.3,25.0,1.0,0.0,100.0,0.0);
                QVERIFY(cp);
                auto gm=GainModule::create(gd.value()->get(),*gp.value());
                auto tm=TransientShaperModule::create(td.value()->get(),*tp.value());
                auto cm=CompressorModule::create(cd.value()->get(),*cp.value());
                QVERIFY(gm&&tm&&cm);
                const auto fmt=format(audio::ChannelLayout::STEREO_LR,rate);
                auto in=make_buffer(fmt,0,l,r),a=make_buffer(fmt,0,l,r),
                    b=make_buffer(fmt,0,l,r),out=make_buffer(fmt,0,l,r);
                QVERIFY(in&&a&&b&&out);
                const auto n=static_cast<std::int64_t>(dynamic_frames);
                const DspProcessSpec spec{fmt,audio::FrameDomainId::SOURCE_PROCESSING_RATE,frame_count(n)};
                const DspProcessContext ctx{frame_range(0,n),true,true};
                QVERIFY((*gm.value())->prepare(spec));QVERIFY((*tm.value())->prepare(spec));QVERIFY((*cm.value())->prepare(spec));
                QVERIFY((*gm.value())->process(in.value()->view(),a.value()->mutable_view(),ctx));
                QVERIFY((*tm.value())->process(a.value()->view(),b.value()->mutable_view(),ctx));
                auto trace=(*cm.value())->process_diagnostic_traces(b.value()->view(),out.value()->mutable_view(),ctx);
                QVERIFY(trace);QCOMPARE(trace.value()->size(),dynamic_frames);
                const auto ol=*out.value()->view().channel(0).value(),orr=*out.value()->view().channel(1).value();
                v3::TransientState ts{};double reduction=0.0,max_error=0.0,max_reduction=0.0,predicted_peak=0.0,actual_peak=0.0;
                const auto fs=static_cast<std::uint32_t>(rate);
                const v3::CompressorCurve curve{threshold,4.0,6.0,{0.3,25.0}};
                const double g=std::pow(10.0,gain_db/20.0);
                for(std::size_t i=0;i<dynamic_frames;++i){
                    const double x=l[i]*g,y=r[i]*g;
                    const auto t=v3::transient_control_step(std::max(std::abs(x),std::abs(y)),ts,-5.0,2.0,fs);
                    QVERIFY(t);ts=t->state;
                    const double u=x*t->linear_gain,v=y*t->linear_gain;
                    const auto target=v3::compressor_target(std::max(std::abs(u),std::abs(v)),curve);QVERIFY(target);
                    const auto next=v3::held_reduction(reduction,*target,curve.ballistics,fs,1U);QVERIFY(next);
                    reduction=*next;
                    const auto cg=v3::compressor_mix_gain(reduction,100.0,0.0);QVERIFY(cg);
                    const double pl=u*(*cg),pr=v*(*cg);
                    QVERIFY(control_near(pl,ol[i])&&control_near(pr,orr[i]));
                    QVERIFY(control_near(reduction,(*trace.value())[i].smoothed_reduction_db_ch0));
                    max_error=std::max({max_error,std::abs(pl-ol[i]),std::abs(pr-orr[i])});
                    max_reduction=std::max(max_reduction,reduction);
                    predicted_peak=std::max({predicted_peak,std::abs(pl),std::abs(pr)});
                    actual_peak=std::max({actual_peak,std::abs(ol[i]),std::abs(orr[i])});
                }
                QVERIFY(control_near(predicted_peak,actual_peak));
                qInfo().nospace()<<"V3_COUPLED_CONTROL rate="<<rate<<" gain_db="<<gain_db
                    <<" translated="<<translate<<" threshold="<<threshold
                    <<" max_reduction_db="<<max_reduction<<" sample_peak="<<actual_peak
                    <<" max_pcm_error="<<max_error;
            }
}


void EngineV3NativeMomentsTest::nativeBindingLedger(){
    namespace m07=rgsml::app::l3_automatch::m07_frozen;
    namespace m08=rgsml::app::l3_automatch::m08_frozen;
    namespace m11=rgsml::app::l3_automatch::m11_frozen;
    m11::NativeFixedPopulation fixed;
    fixed.exact_independent_fixed_and_endpoint_safety_attested=true;
    for(const auto& b:m07::kBindings){
        m08::AuthenticatedPairSlot slot{std::string(b.binding_id),std::string(b.source_feature_id),
            "synthetic-definition",true,{}};
        const auto n=b.component_share==m07::ComponentShare::thirds?3U:
            b.component_share==m07::ComponentShare::configured_n?2U:1U;
        for(unsigned j=0;j<n;++j)slot.configured.push_back({true,1.0,{12.0},{9.0},12.0,true});
        fixed.measured_fixed.push_back(std::move(slot));
    }
    fixed.measured_fixed[6].configured[1].current_valid=false;
    fixed.measured_fixed[6].configured[1].paired_native_support=0.0;
    fixed.measured_fixed[6].configured[1].prepared.z.reset();
    fixed.measured_fixed[6].configured[1].reference.z.reset();
    fixed.measured_fixed[6].configured[1].current_candidate_z.reset();
    auto candidate=fixed.measured_fixed;
    candidate[0].configured[0].current_candidate_z=11.0;
    candidate[6].configured[0].current_candidate_z=10.0;
    const m08::AmountConfig amount{0.5,{1.0,1.0,1.0,1.0},1U};
    const std::array<bool,4> requested{true,true,false,true},corrective{true,true,false,false};
    const auto ledger=v3::build_native_binding_ledger(fixed,candidate,amount,requested,corrective);
    QVERIFY(ledger);QVERIFY(ledger->authoritative_cost.valid_measured());QVERIFY(ledger->binding_loss);
    QVERIFY(!ledger->authorizes_apply());
    const auto& first=ledger->rows.front();
    QCOMPARE(first.binding_id,candidate[0].binding_id);
    QCOMPARE(*first.reference_minus_fixed,-3.0);
    QCOMPARE(*first.reference_minus_candidate,-2.0);
    QCOMPARE(*first.desired_minus_candidate,-0.5);
    QCOMPARE(*first.standardized_target_residual,0.5);
    bool saw_missing=false,saw_unrequested=false,saw_requested_not_corrective=false;
    for(const auto& row:ledger->rows){
        if(!row.valid_current){saw_missing=true;QVERIFY(!row.desired_minus_candidate);}
        if(row.domain==m07::Domain::stereo){saw_unrequested=true;QVERIFY(!row.requested&&!row.corrective);}
        if(row.domain==m07::Domain::loudness){saw_requested_not_corrective=true;QVERIFY(row.requested&&!row.corrective);}
    }
    QVERIFY(saw_missing&&saw_unrequested&&saw_requested_not_corrective);
    candidate[0].exact_feature_dependency="mismatch";
    QVERIFY(!v3::build_native_binding_ledger(fixed,candidate,amount,requested,corrective));
    candidate=fixed.measured_fixed;
    QVERIFY(!v3::build_native_binding_ledger(fixed,candidate,amount,requested,{true,true,true,false}));
}

} // namespace
} // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::EngineV3NativeMomentsTest)
#include "test_engine_v3_native_moments.moc"
