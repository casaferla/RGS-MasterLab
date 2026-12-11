#include "../render/render_test_support.hpp"
#include "engine_v3/gain_moment_prediction.hpp"
#include "engine_v3/ms_moment_prediction.hpp"
#include "engine_v3/native_spectral_transfer.hpp"
#include <rgsml/dsp/parametric_eq_module.hpp>
#include <rgsml/dsp/multiband_eq_module.hpp>
#include <numbers>
#include <string>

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

} // namespace
} // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::EngineV3NativeMomentsTest)
#include "test_engine_v3_native_moments.moc"
