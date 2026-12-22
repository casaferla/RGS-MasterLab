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
    void cooperativeCancellationPreservesObservation();
    void invalidSupportAndGlobalNonfinite();
    void rawRequestProvenanceAndFreshness();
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

void DcObservationTest::cooperativeCancellationPreservesObservation()
{
    const std::array<double,3> samples{1.0,0x1p-54,-1.0};
    auto input=make_buffer(ChannelLayout::MONO_C,0,samples);
    QVERIFY(input);
    const auto full=frame_range(0,3);
    std::atomic<bool> cancel{true};
    const auto refused=observe_dc_mean_cancellable(input.value()->view(),full,full,&cancel);
    QVERIFY(!refused);
    QCOMPARE(refused.error()->message(),std::string("DC_OBSERVATION_CANCELLED"));
    cancel.store(false);
    const auto controlled=observe_dc_mean_cancellable(input.value()->view(),full,full,&cancel);
    const auto serial=observe_dc_mean(input.value()->view(),full,full);
    QVERIFY(controlled&&serial);
    QVERIFY(controlled.value()->means_fs==serial.value()->means_fs);
    QCOMPARE(std::bit_cast<std::uint64_t>(*controlled.value()->means_fs[0]),
        std::bit_cast<std::uint64_t>(*serial.value()->means_fs[0]));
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
void DcObservationTest::rawRequestProvenanceAndFreshness() {
    const auto a=core::ResourceReference::create("test","opaque:raw",true,false,"a");
    const auto renamed=core::ResourceReference::create("test","opaque:raw",true,false,"renamed");
    const auto other=core::ResourceReference::create("test","opaque:other",true,false);
    const auto unreadable=core::ResourceReference::create("test","opaque:raw",false,true);
    QVERIFY(a&&renamed&&other&&unreadable);
    const std::array<double,5> samples{-9.0,0.5,0.75,0.25,8.0};
    for(const std::int64_t rate:{44100,48000,88200,96000,176400,192000}){
        const auto fmt=format(ChannelLayout::MONO_C,rate);
        auto src=make_buffer(fmt,0,samples);
        QVERIFY(src);
        const auto full=frame_range(0,5),support=frame_range(1,4);
        const RawDcObservationRequest request{*a.value(),7,11,13,fmt,full,support,
            DcAnalysisScopeOrigin::explicit_selection};
        const auto observed=observe_raw_dc_mean(src.value()->view(),request);
        QVERIFY(observed);
        const auto& result=*observed.value();
        QVERIFY(result.matches_current_request(request));
        QVERIFY(result.measurement().means_fs[0]);
        QCOMPARE(*result.measurement().means_fs[0],0.5);
        QVERIFY(!result.measurement().means_fs[1]);
        auto current=request;
        current.resource=*renamed.value();
        QVERIFY(result.matches_current_request(current));
        current.resource=*other.value();
        QVERIFY(!result.matches_current_request(current));
        current=request; ++current.owner_epoch;
        QVERIFY(!result.matches_current_request(current));
        current=request; ++current.source_generation;
        QVERIFY(!result.matches_current_request(current));
        current=request; ++current.request_revision;
        QVERIFY(!result.matches_current_request(current));
        current=request; current.analysis_range=frame_range(2,5);
        QVERIFY(!result.matches_current_request(current));
        current=request; current.scope_origin=DcAnalysisScopeOrigin::full_source;
        QVERIFY(!result.matches_current_request(current));
        QVERIFY(!observe_raw_dc_mean(src.value()->view(),current));
        current.analysis_range=full;
        QVERIFY(observe_raw_dc_mean(src.value()->view(),current));
        current.scope_origin=DcAnalysisScopeOrigin::explicit_selection;
        const auto selectedFull=observe_raw_dc_mean(src.value()->view(),current);
        QVERIFY(selectedFull);
        current.scope_origin=DcAnalysisScopeOrigin::full_source;
        QVERIFY(!selectedFull.value()->matches_current_request(current));
        current=request; current.request_revision=0;
        QVERIFY(!observe_raw_dc_mean(src.value()->view(),current));
        current=request; current.resource=*unreadable.value();
        QVERIFY(!observe_raw_dc_mean(src.value()->view(),current));
        current=request; current.native_format=format(ChannelLayout::STEREO_LR,rate);
        QVERIFY(!observe_raw_dc_mean(src.value()->view(),current));
        current=request; current.source_range=frame_range(0,6);
        QVERIFY(!observe_raw_dc_mean(src.value()->view(),current));
        auto mutableSource=src.value()->mutable_view();
        mutableSource.channel(0).value()->front()=std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!observe_raw_dc_mean(mutableSource.as_const(),request));
    }
}

} // namespace
} // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::DcObservationTest)
#include "test_dc_observation.moc"
