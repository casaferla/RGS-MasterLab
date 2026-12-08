#include "../render/render_test_support.hpp"
#include <rgsml/dsp/dc_observation.hpp>
#include <QtTest/QTest>
#include <array>
#include <limits>

namespace rgsml::tests {
namespace {
using namespace render_support;
using namespace dsp;
using audio::ChannelLayout;

class DcObservationTest final : public QObject {
    Q_OBJECT
private slots:
    void sixRatesAndDeclaredSupport();
    void finiteExtremeAndCancellation();
    void invalidSupportAndGlobalNonfinite();
};

void DcObservationTest::sixRatesAndDeclaredSupport() {
    const std::array<double,5> l{-9.0,0.5,0.75,0.25,8.0};
    const std::array<double,5> r{9.0,-0.5,-0.75,-0.25,-8.0};
    for(const std::int64_t rate:{44100,48000,88200,96000,176400,192000}){
        auto src=make_buffer(format(ChannelLayout::STEREO_LR,rate),0,l,r);
        QVERIFY(src);
        const auto initial=bits(src.value()->view());
        const auto full=frame_range(0,5),support=frame_range(1,4);
        const auto measured=observe_dc_mean(src.value()->view(),full,support);
        QVERIFY(measured);
        const auto& m=*measured.value();
        QVERIFY(m.source_range==full&&m.analysis_range==support);
        QCOMPARE(m.format.sample_rate().value(),rate);
        QCOMPARE(m.sample_count.value(),std::int64_t{3});
        QVERIFY(m.means_fs[0]&&m.means_fs[1]);
        QCOMPARE(*m.means_fs[0],0.5);
        QCOMPARE(*m.means_fs[1],-0.5);
        QCOMPARE(bits(src.value()->view()),initial);
    }
}

void DcObservationTest::finiteExtremeAndCancellation() {
    const auto max=std::numeric_limits<double>::max();
    const std::array<double,3> all{max,max,max};
    auto src=make_buffer(ChannelLayout::MONO_C,0,all);
    QVERIFY(src);
    const auto full=frame_range(0,3);
    auto measured=observe_dc_mean(src.value()->view(),full,full);
    QVERIFY(measured&&measured.value()->means_fs[0]);
    QCOMPARE(*measured.value()->means_fs[0],max);
    QVERIFY(!measured.value()->means_fs[1]);
    const std::array<double,3> cancellation{1.0,0x1p-54,-1.0};
    auto small=make_buffer(ChannelLayout::MONO_C,0,cancellation);
    QVERIFY(small);
    measured=observe_dc_mean(small.value()->view(),full,full);
    QVERIFY(measured&&measured.value()->means_fs[0]);
    QCOMPARE(*measured.value()->means_fs[0],0x1p-54/3.0);
    const std::array<double,3> silent{-0.0,0.0,-0.0};
    auto silence=make_buffer(ChannelLayout::MONO_C,0,silent);
    QVERIFY(silence);
    measured=observe_dc_mean(silence.value()->view(),full,full);
    QVERIFY(measured&&measured.value()->means_fs[0]);
    QCOMPARE(std::bit_cast<std::uint64_t>(*measured.value()->means_fs[0]),UINT64_C(0));
}

void DcObservationTest::invalidSupportAndGlobalNonfinite() {
    const std::array<double,4> l{0.0,0.25,0.5,0.0};
    const std::array<double,4> r{0.0,0.0,0.0,0.0};
    auto src=make_buffer(ChannelLayout::STEREO_LR,0,l,r);
    QVERIFY(src);
    const auto full=frame_range(0,4),support=frame_range(1,3);
    QVERIFY(!observe_dc_mean(src.value()->view(),full,frame_range(1,1)));
    QVERIFY(!observe_dc_mean(src.value()->view(),full,frame_range(1,5)));
    const auto cropped=src.value()->view().subview(core::FrameIndex{1},frame_count(2));
    QVERIFY(cropped);
    QVERIFY(!observe_dc_mean(*cropped.value(),full,support));
    auto view=src.value()->mutable_view();
    view.channel(1).value()->back()=std::numeric_limits<double>::infinity();
    const auto invalid=observe_dc_mean(view.as_const(),full,support);
    QVERIFY(!invalid);
    QCOMPARE(invalid.error()->code(),core::ErrorCode::InvalidAudioSample);
}
} // namespace
} // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::DcObservationTest)
#include "test_dc_observation.moc"
