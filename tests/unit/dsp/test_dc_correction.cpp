#include "../render/render_test_support.hpp"
#include <rgsml/dsp/dc_correction.hpp>
#include "../../../app/src/internal/ah_dc_review_replay.hpp"
#include <QtTest/QTest>
#include <array>
#include <limits>

namespace rgsml::tests {
namespace {
using namespace render_support;
using namespace dsp;
using audio::ChannelLayout;

class DcCorrectionTest final : public QObject {
    Q_OBJECT
private slots:
    void explicitParameters();
    void sixRatesScopeAndChunkIdentity();
    void monoIdentityAndInvalidInput();
    void fullSourcePreflight();
    void explicitWindowMatchesCompleteRealization();
    void cancellableRealizationPreservesNativeBits();
    void reviewSingleDcRecomposesFromRawAndRestoresExactBits();
};

void DcCorrectionTest::explicitParameters() {
    const std::array<double,2> edge{-0.25,0.25};
    QVERIFY(DcCorrectionParameters::create(ChannelLayout::STEREO_LR,edge));
    QVERIFY(!DcCorrectionParameters::create(ChannelLayout::MONO_C,edge));
    for(double bad:{-0.25001,0.25001,std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::infinity()}){
        const std::array<double,1> value{bad};
        QVERIFY(!DcCorrectionParameters::create(ChannelLayout::MONO_C,value));
    }
}

void DcCorrectionTest::sixRatesScopeAndChunkIdentity() {
    const std::array<double,2> offsets{0.125,-0.25};
    const auto p=DcCorrectionParameters::create(ChannelLayout::STEREO_LR,offsets);
    QVERIFY(p);
    const std::array<double,7> left{-0.0,0.125,0.625,-0.375,1.5,-1.5,-0.0};
    const std::array<double,7> right{0.0,-0.25,0.25,-0.75,-1.5,1.5,0.0};
    const std::array<double,7> expectedL{-0.0,0.125,0.5,-0.5,1.375,-1.625,-0.0};
    const std::array<double,7> expectedR{0.0,-0.25,0.5,-0.5,-1.25,1.75,0.0};
    for(const std::int64_t rate:{44100,48000,88200,96000,176400,192000}){
        const auto fmt=format(ChannelLayout::STEREO_LR,rate);
        auto input=make_buffer(fmt,10,left,right);
        auto full=make_buffer(fmt,10,left,right);
        auto chunk=make_buffer(fmt,10,left,right);
        auto expected=make_buffer(fmt,10,expectedL,expectedR);
        QVERIFY(input&&full&&chunk&&expected);
        const auto original=bits(input.value()->view());
        const auto scope=frame_range(12,16);
        QVERIFY(subtract_stored_dc(*p.value(),scope,input.value()->view(),full.value()->mutable_view()));
        for(const auto start:{10,13,16}){
            const auto count=frame_count(start==16?1:3);
            auto in=input.value()->view().subview(core::FrameIndex{start},count);
            auto out=chunk.value()->mutable_view().subview(core::FrameIndex{start},count);
            QVERIFY(in&&out);
            QVERIFY(subtract_stored_dc(*p.value(),scope,*in.value(),*out.value()));
        }
        QCOMPARE(bits(full.value()->view()),bits(expected.value()->view()));
        QCOMPARE(bits(chunk.value()->view()),bits(full.value()->view()));
        QCOMPARE(bits(input.value()->view()),original);
    }
}

void DcCorrectionTest::monoIdentityAndInvalidInput() {
    const std::array<double,1> zero{-0.0};
    const auto p=DcCorrectionParameters::create(ChannelLayout::MONO_C,zero);
    QVERIFY(p);
    const std::array<double,3> samples{-0.0,1.5,-2.0};
    const std::array<double,3> sentinel{0.25,0.5,0.75};
    auto input=make_buffer(ChannelLayout::MONO_C,0,samples);
    auto output=make_buffer(ChannelLayout::MONO_C,0,sentinel);
    QVERIFY(input&&output);
    const auto scope=frame_range(1,2);
    QVERIFY(subtract_stored_dc(*p.value(),scope,input.value()->view(),output.value()->mutable_view()));
    QCOMPARE(bits(input.value()->view()),bits(output.value()->view()));
    const auto original=bits(output.value()->view());
    auto in=input.value()->mutable_view();
    in.channel(0).value()->front()=std::numeric_limits<double>::quiet_NaN();
    // Even outside the processing scope the nonfinite block is refused.
    QVERIFY(!subtract_stored_dc(*p.value(),scope,in.as_const(),output.value()->mutable_view()));
    QCOMPARE(bits(output.value()->view()),original);
    in.channel(0).value()->front()=0.0;
    QVERIFY(!subtract_stored_dc(*p.value(),scope,in.as_const(),in));
}

void DcCorrectionTest::fullSourcePreflight() {
    const std::array<double,2> offsets{0.125,-0.25};
    const auto p=DcCorrectionParameters::create(ChannelLayout::STEREO_LR,offsets);
    QVERIFY(p);
    const std::array<double,1> monoOffset{0.125};
    const auto mono=DcCorrectionParameters::create(ChannelLayout::MONO_C,monoOffset);
    QVERIFY(mono);
    const std::array<double,5> left{-0.0,0.125,0.625,-0.375,1.5};
    const std::array<double,5> right{0.0,-0.25,0.25,-0.75,-1.5};
    const auto full=frame_range(0,5),scope=frame_range(1,4);
    for(const std::int64_t rate:{44100,48000,88200,96000,176400,192000}){
        auto src=make_buffer(format(ChannelLayout::STEREO_LR,rate),0,left,right);
        QVERIFY(src);
        const auto before=bits(src.value()->view());
        QVERIFY(preflight_stored_dc(*p.value(),scope,src.value()->view(),full));
        QCOMPARE(bits(src.value()->view()),before);
        QVERIFY(!preflight_stored_dc(*mono.value(),scope,src.value()->view(),full));
        QVERIFY(!preflight_stored_dc(*p.value(),frame_range(1,6),src.value()->view(),full));
        QVERIFY(!preflight_stored_dc(*p.value(),scope,src.value()->view(),frame_range(0,6)));
        const auto crop=src.value()->view().subview(core::FrameIndex{1},frame_count(3));
        QVERIFY(crop);
        QVERIFY(!preflight_stored_dc(*p.value(),scope,*crop.value(),full));
        auto view=src.value()->mutable_view();
        view.channel(1).value()->back()=std::numeric_limits<double>::infinity();
        auto refusal=preflight_stored_dc(*p.value(),scope,view.as_const(),full);
        QVERIFY(!refusal);
        QCOMPARE(refusal.error()->code(),core::ErrorCode::InvalidAudioSample);
        view.channel(1).value()->back()=right.back();
        view.channel(0).value()->front()=std::numeric_limits<double>::quiet_NaN();
        refusal=preflight_stored_dc(*p.value(),scope,view.as_const(),full);
        QVERIFY(!refusal);
        QCOMPARE(refusal.error()->code(),core::ErrorCode::InvalidAudioSample);
    }
}

void DcCorrectionTest::reviewSingleDcRecomposesFromRawAndRestoresExactBits()
{
    using namespace rgsml::app::ah_insight;
    const RunKey run{51,1};
    const Mapping mapping{"fixture-dc","stored-dc"};
    const std::array<double,2> offsets{0.125,-0.25};
    const std::array<double,5> left{-0.0,0.5,-0.5,0.25,0.0};
    const std::array<double,5> right{0.0,0.25,-0.75,0.5,-0.0};
    const std::array<double,5> correctedL{-0.0,0.375,-0.625,0.125,0.0};
    const std::array<double,5> correctedR{0.0,0.5,-0.5,0.75,-0.0};
    const auto full=frame_range(0,5),scope=frame_range(1,4);
    for(const std::int64_t rate:{44100,48000,88200,96000,176400,192000}){
        for(const auto layout:{ChannelLayout::MONO_C,ChannelLayout::STEREO_LR}){
            const auto fmt=format(layout,rate);
            const auto channels=layout==ChannelLayout::MONO_C?1U:2U;
            const auto parameters=DcCorrectionParameters::create(layout,
                std::span<const double>(offsets.data(),channels));
            QVERIFY(parameters);
            auto raw=channels==1?make_buffer(fmt,0,left):make_buffer(fmt,0,left,right);
            auto expected=channels==1?make_buffer(fmt,0,correctedL):make_buffer(fmt,0,correctedL,correctedR);
            QVERIFY(raw&&expected);
            const auto rawBits=bits(raw.value()->view());
            const Region region{1,4,channels==1?Id{1}:Id{3}};
            Projection projection;
            QVERIFY(projection.begin(run,{mapping}));
            const auto event=[&](Id seq,Stage stage) {
                return Event{run,seq,1,mapping,stage,region};
            };
            QVERIFY(projection.ingest(event(1,Stage::candidate_started)));
            QVERIFY(projection.ingest(event(2,Stage::intervention_applied)));
            ReviewHistory history(projection,run);
            const auto selection=projection.instance_review_selection(run,1);
            QVERIFY(selection);
            const auto veto=history.veto(*selection);
            QVERIFY(veto);
            const DcReviewRecipe recipe{run,1,mapping,fmt,full,scope,*parameters.value(),
                rgsml::app::internal::rp_native_pcm_sha256_v1(raw.value()->view()),
                rgsml::app::internal::rp_native_pcm_sha256_v1(expected.value()->view())};
            auto vetoPcm=replay_single_dc_review(recipe,*veto,projection,raw.value()->view(),frame_count(2));
            QVERIFY(vetoPcm);
            QCOMPARE(bits(vetoPcm.value()->view()),rawBits);
            QVERIFY(projection.review_trash().empty());
            QVERIFY(history.acknowledge(*veto,{event(3,Stage::review_veto_committed)}));
            const auto undo=history.undo();
            QVERIFY(undo);
            auto wrongRecipe=recipe;
            wrongRecipe.applied_digest=QString(64,QLatin1Char('0'));
            QVERIFY(!replay_single_dc_review(wrongRecipe,*undo,projection,raw.value()->view(),frame_count(2)));
            std::atomic<bool> cancel{true};
            QVERIFY(!replay_single_dc_review(recipe,*undo,projection,raw.value()->view(),frame_count(2),&cancel));
            for(const auto block:{1,2,16}){
                const auto restored=replay_single_dc_review(recipe,*undo,projection,raw.value()->view(),frame_count(block));
                QVERIFY(restored);
                QCOMPARE(bits(restored.value()->view()),bits(expected.value()->view()));
            }
            QCOMPARE(bits(raw.value()->view()),rawBits);
            QCOMPARE(projection.review_trash().size(),std::size_t(1));
            QVERIFY(history.acknowledge(*undo,{event(4,Stage::review_restore_committed)}));
            QVERIFY(!replay_single_dc_review(recipe,*undo,projection,raw.value()->view(),frame_count(2)));
            const auto redo=history.redo();
            QVERIFY(redo);
            auto redoPcm=replay_single_dc_review(recipe,*redo,projection,raw.value()->view(),frame_count(2));
            QVERIFY(redoPcm);
            QCOMPARE(bits(redoPcm.value()->view()),rawBits);
        }
    }
}

void DcCorrectionTest::cancellableRealizationPreservesNativeBits()
{
    const std::array<double,1> offsets{0.125};
    const auto p=DcCorrectionParameters::create(ChannelLayout::MONO_C,offsets);
    QVERIFY(p);
    const std::array<double,5> samples{-0.0,0.5,-0.5,0.25,0.0};
    auto input=make_buffer(ChannelLayout::MONO_C,0,samples);
    QVERIFY(input);
    const auto full=frame_range(0,5),scope=frame_range(1,4);
    const auto before=bits(input.value()->view());
    std::atomic<bool> cancel{true};
    const auto refused=materialize_stored_dc_window_cancellable(*p.value(),scope,input.value()->view(),
        full,full,frame_count(3),&cancel);
    QVERIFY(!refused);
    QCOMPARE(refused.error()->message(),std::string("DC_CORRECTION_CANCELLED"));
    cancel.store(false);
    const auto controlled=materialize_stored_dc_window_cancellable(*p.value(),scope,input.value()->view(),
        full,full,frame_count(3),&cancel);
    const auto serial=materialize_stored_dc_window(*p.value(),scope,input.value()->view(),
        full,full,frame_count(3));
    QVERIFY(controlled&&serial);
    QCOMPARE(bits(controlled.value()->view()),bits(serial.value()->view()));
    QCOMPARE(bits(input.value()->view()),before);
}

void DcCorrectionTest::explicitWindowMatchesCompleteRealization()
{
    const std::array<double,2> offsets{0.125,-0.25};
    const std::array<double,7> left{-0.0,0.125,0.625,-0.375,1.5,-1.5,-0.0};
    const std::array<double,7> right{0.0,-0.25,0.25,-0.75,-1.5,1.5,0.0};
    const std::array<double,7> expectedL{-0.0,0.125,0.5,-0.5,1.375,-1.625,-0.0};
    const std::array<double,7> expectedR{0.0,-0.25,0.5,-0.5,-1.25,1.75,0.0};
    const auto full=frame_range(0,7),scope=frame_range(2,6);
    for(const std::int64_t rate:{44100,48000,88200,96000,176400,192000}){
        for(const auto layout:{ChannelLayout::MONO_C,ChannelLayout::STEREO_LR}){
            const auto fmt=format(layout,rate);
            const auto n=layout==ChannelLayout::MONO_C?1U:2U;
            const auto p=DcCorrectionParameters::create(layout,
                std::span<const double>{offsets.data(),n});
            QVERIFY(p);
            auto input=layout==ChannelLayout::MONO_C?make_buffer(fmt,0,left):make_buffer(fmt,0,left,right);
            auto expected=layout==ChannelLayout::MONO_C?make_buffer(fmt,0,expectedL):make_buffer(fmt,0,expectedL,expectedR);
            QVERIFY(input&&expected);
            const auto before=bits(input.value()->view());
            auto realized=materialize_stored_dc_window(*p.value(),scope,input.value()->view(),
                full,full,frame_count(3));
            QVERIFY(realized);
            QCOMPARE(bits(realized.value()->view()),bits(expected.value()->view()));
            for(const auto window:{frame_range(0,2),frame_range(1,5),frame_range(4,7),frame_range(6,7)}){
                const auto length=window.length();
                QVERIFY(length);
                for(const auto block:{1,2,16}){
                    auto preview=materialize_stored_dc_window(*p.value(),scope,input.value()->view(),
                        full,window,frame_count(block));
                    QVERIFY(preview);
                    const auto slice=realized.value()->view().subview(window.begin(),*length.value());
                    QVERIFY(slice);
                    QVERIFY(preview.value()->view().absolute_range()==window);
                    QCOMPARE(bits(preview.value()->view()),bits(*slice.value()));
                }
            }
            QCOMPARE(bits(input.value()->view()),before);
            QVERIFY(!materialize_stored_dc_window(*p.value(),scope,input.value()->view(),
                full,frame_range(0,8),frame_count(3)));
            QVERIFY(!materialize_stored_dc_window(*p.value(),scope,input.value()->view(),
                full,frame_range(0,2),frame_count(0)));
            auto invalid=input.value()->mutable_view();
            invalid.channel(n-1U).value()->back()=std::numeric_limits<double>::quiet_NaN();
            const auto refused=materialize_stored_dc_window(*p.value(),scope,invalid.as_const(),
                full,frame_range(0,2),frame_count(1));
            QVERIFY(!refused);
            QCOMPARE(refused.error()->code(),core::ErrorCode::InvalidAudioSample);
        }
    }
}

} // namespace
} // namespace rgsml::tests

QTEST_APPLESS_MAIN(rgsml::tests::DcCorrectionTest)
#include "test_dc_correction.moc"
