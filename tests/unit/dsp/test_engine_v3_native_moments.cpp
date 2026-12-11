#include "../render/render_test_support.hpp"
#include "engine_v3/gain_moment_prediction.hpp"
#include "engine_v3/ms_moment_prediction.hpp"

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

} // namespace
} // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::EngineV3NativeMomentsTest)
#include "test_engine_v3_native_moments.moc"
