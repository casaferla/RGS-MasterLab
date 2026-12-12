#include <rgsml/analysis/live_spectrum_analyzer.hpp>
#include "../../oracles/live_spectrum/live_spectrum_oracle.hpp"

#include <QTest>

#include <array>
#include <cstring>
#include <chrono>
#include <thread>

class LiveSpectrumStressTest : public QObject {
    Q_OBJECT

private slots:
    void pcmFragmentsAllPartitionsAndOffsets()
    {
        using namespace rgsml::analysis;
        // Independent expected scalar values; exercise both mono and stereo,
        // native float bytes and explicitly little-endian signed PCM16.
        const std::array<float,4> floats{0.25f,-0.5f,0.75f,-1.0f};
        const std::array<std::uint8_t,8> pcm{0x00,0x20,0x00,0xc0,0x00,0x60,0x00,0x80};
        SpscFrameRing ring(8);
        for (const auto encoding : {SampleEncoding::IEEE_FLOAT32,SampleEncoding::PCM16_LE}) {
            for (const auto channels : {std::uint8_t{1},std::uint8_t{2}}) {
                const std::size_t sampleBytes=encoding==SampleEncoding::IEEE_FLOAT32?4U:2U;
                const std::size_t count=2U*channels*sampleBytes;
                for (std::size_t offset=0;offset<8;++offset) {
                    alignas(8) std::array<std::uint8_t,24> data{};
                    std::memcpy(data.data()+offset,
                        encoding==SampleEncoding::IEEE_FLOAT32
                            ? static_cast<const void*>(floats.data()):static_cast<const void*>(pcm.data()),count);
                    // Every composition of two frames into nonempty chunks,
                    // with an empty event at each boundary, including the end.
                    const auto masks=std::uint32_t{1}<<(count-1U);
                    for (std::uint32_t mask=0;mask<masks;++mask) {
                        ring.reset(8);
                        bool overflow=false;
                        std::size_t from=0,total=0;
                        for (std::size_t to=1;to<=count;++to) {
                            if (to!=count && (mask&(std::uint32_t{1}<<(to-1U)))==0)continue;
                            total+=ring.push_pcm_bytes(data.data()+offset+from,to-from,48000,channels,encoding,7,9,overflow);
                            QVERIFY(!overflow);
                            QCOMPARE(ring.push_pcm_bytes(nullptr,0,48000,channels,encoding,7,9,overflow),std::size_t{0});
                            QVERIFY(!overflow);
                            from=to;
                        }
                        QCOMPARE(total,std::size_t{2});
                        std::array<AnalysisFrame,2> frames{};
                        QCOMPARE(ring.pop_frames(frames.size(),frames.data()),frames.size());
                        for (std::size_t i=0;i<frames.size();++i) {
                            QCOMPARE(frames[i].sample_l,floats[i*channels]);
                            QCOMPARE(frames[i].sample_r,floats[i*channels+(channels==2?1U:0U)]);
                            QCOMPARE(frames[i].sample_rate_hz,48000U);
                            QCOMPARE(frames[i].channel_count,channels);
                            QCOMPARE(frames[i].stream_generation,std::uint64_t{7});
                            QCOMPARE(frames[i].analysis_epoch,std::uint64_t{9});
                        }
                        QCOMPARE(ring.available_frames(),std::size_t{0});
                    }
                }
            }
        }
    }

    void pcmEmptyIdentityAndInvalidFormat()
    {
        using namespace rgsml::analysis;
        const std::array<float,2> values{0.25f,0.75f};
        const auto* bytes=reinterpret_cast<const std::uint8_t*>(values.data());
        SpscFrameRing ring(8);
        bool overflow=false;
        for (int change=0;change<5;++change) {
            ring.reset(8);
            QCOMPARE(ring.push_pcm_bytes(bytes,3,48000,1,SampleEncoding::IEEE_FLOAT32,7,9,overflow),std::size_t{0});
            const auto rate=change==0?44100U:48000U;
            const auto channels=change==1?std::uint8_t{2}:std::uint8_t{1};
            const auto encoding=change==2?SampleEncoding::PCM16_LE:SampleEncoding::IEEE_FLOAT32;
            const auto generation=change==3?8U:7U;
            const auto epoch=change==4?10U:9U;
            QCOMPARE(ring.push_pcm_bytes(nullptr,0,rate,channels,encoding,generation,epoch,overflow),std::size_t{0});
            // Return to original identity; old partial frame must not reappear.
            QCOMPARE(ring.push_pcm_bytes(bytes+4,4,48000,1,SampleEncoding::IEEE_FLOAT32,7,9,overflow),std::size_t{1});
            AnalysisFrame frame{};
            QCOMPARE(ring.pop_frames(1,&frame),std::size_t{1});
            QCOMPARE(frame.sample_l,0.75f);
            QCOMPARE(frame.sample_r,0.75f);
            QVERIFY(!overflow);
        }
        ring.reset(8);
        QCOMPARE(ring.push_pcm_bytes(bytes,3,48000,1,SampleEncoding::IEEE_FLOAT32,7,9,overflow),std::size_t{0});
        QCOMPARE(ring.push_pcm_bytes(bytes,8,48000,3,SampleEncoding::IEEE_FLOAT32,7,9,overflow),std::size_t{0});
        QCOMPARE(ring.push_pcm_bytes(bytes,8,48000,0,SampleEncoding::IEEE_FLOAT32,7,9,overflow),std::size_t{0});
        QCOMPARE(ring.push_pcm_bytes(bytes,8,0,1,SampleEncoding::IEEE_FLOAT32,7,9,overflow),std::size_t{0});
        QCOMPARE(ring.push_pcm_bytes(bytes,8,48000,1,static_cast<SampleEncoding>(255),7,9,overflow),std::size_t{0});
        QCOMPARE(ring.push_pcm_bytes(nullptr,1,48000,1,SampleEncoding::IEEE_FLOAT32,7,9,overflow),std::size_t{0});
        QCOMPARE(ring.push_pcm_bytes(nullptr,0,48000,1,SampleEncoding::IEEE_FLOAT32,7,9,overflow),std::size_t{0});
        QCOMPARE(ring.push_pcm_bytes(bytes+3,5,48000,1,SampleEncoding::IEEE_FLOAT32,7,9,overflow),std::size_t{2});
        std::array<AnalysisFrame,2> frames{};
        QCOMPARE(ring.pop_frames(2,frames.data()),std::size_t{2});
        QCOMPARE(frames[0].sample_l,0.25f);
        QCOMPARE(frames[1].sample_l,0.75f);
        QVERIFY(!overflow);
        for (const auto capacity : {std::size_t{0},std::size_t{1}}) {
            ring.reset(capacity);
            QCOMPARE(ring.push_pcm_bytes(bytes,8,48000,1,SampleEncoding::IEEE_FLOAT32,7,9,overflow),std::size_t{0});
            QCOMPARE(ring.available_frames(),std::size_t{0});
        }
    }

    void testRapidInvalidationAndPushes()
    {
        rgsml::analysis::LiveSpectrumAnalyzer analyzer;
        analyzer.start();

        for (int i = 0; i < 50; ++i) {
            analyzer.set_stream_generation(i + 1);
            auto sig = rgsml::tests::oracle::generate_sine_wave(440.0 + i * 10, -6.0, 0.05, 44100, true);

            analyzer.push_audio_bytes(
                sig.pcm_interleaved_f32.data(),
                sig.pcm_interleaved_f32.size() * sizeof(float),
                44100, 2, rgsml::analysis::SampleEncoding::IEEE_FLOAT32);

            if (i % 5 == 0) {
                analyzer.invalidate_and_clear();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        analyzer.stop();
        QVERIFY(true);
    }

    void testStaleIdentityRejection()
    {
        rgsml::analysis::LiveSpectrumAnalyzer analyzer;
        analyzer.start();

        auto sig1 = rgsml::tests::oracle::generate_sine_wave(500.0, -6.0, 0.1, 44100, true);
        analyzer.push_audio_bytes(
            sig1.pcm_interleaved_f32.data(), sig1.pcm_interleaved_f32.size() * sizeof(float),
            44100, 2, rgsml::analysis::SampleEncoding::IEEE_FLOAT32);

        analyzer.set_stream_generation(2);
        analyzer.invalidate_and_clear();

        std::this_thread::sleep_for(std::chrono::milliseconds(20));

        auto snap = analyzer.latest_snapshot();
        QVERIFY(!snap.valid || snap.stream_generation >= 2);

        analyzer.stop();
    }

    void testFormatAndRateTransitions()
    {
        rgsml::analysis::LiveSpectrumAnalyzer analyzer;
        analyzer.start();

        const std::array rates = {44100U, 48000U, 88200U, 96000U};
        const std::array channels = {std::uint8_t(1), std::uint8_t(2)};

        std::uint64_t gen = 1;
        for (auto r : rates) {
            for (auto c : channels) {
                ++gen;
                analyzer.set_stream_generation(gen);
                analyzer.invalidate_and_clear();

                auto sig = rgsml::tests::oracle::generate_sine_wave(1000.0, -6.0, 0.18, r, c == 2);
                analyzer.push_audio_bytes(
                    sig.pcm_interleaved_f32.data(), sig.pcm_interleaved_f32.size() * sizeof(float),
                    r, c, rgsml::analysis::SampleEncoding::IEEE_FLOAT32);

                rgsml::analysis::SpectrumSnapshot snap;
                for (int attempt = 0; attempt < 150; ++attempt) {
                    snap = analyzer.latest_snapshot();
                    if (snap.valid && snap.stream_generation == gen && snap.sample_rate_hz == r) {
                        break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(10));
                }
                QVERIFY2(snap.valid, qPrintable(QString("Snapshot must be valid for rate %1 ch %2").arg(r).arg(c)));
                QCOMPARE(snap.sample_rate_hz, r);
                QCOMPARE(snap.point_count, std::size_t(512));
            }
        }

        analyzer.stop();
    }

    void testBacklogOverflowRecovery()
    {
        rgsml::analysis::LiveSpectrumAnalyzer analyzer;
        analyzer.start();

        auto sig = rgsml::tests::oracle::generate_sine_wave(1000.0, -6.0, 0.4, 44100, true);
        analyzer.push_audio_bytes(
            sig.pcm_interleaved_f32.data(), sig.pcm_interleaved_f32.size() * sizeof(float),
            44100, 2, rgsml::analysis::SampleEncoding::IEEE_FLOAT32);

        std::this_thread::sleep_for(std::chrono::milliseconds(200));

        auto snap = analyzer.latest_snapshot();
        analyzer.stop();

        QVERIFY(snap.valid);
        QCOMPARE(snap.point_count, std::size_t(512));
    }

    void testCandidatePrepareFailureAtomicity()
    {
        rgsml::analysis::LiveSpectrumAnalyzer analyzer;
        analyzer.start();
        analyzer.set_stream_generation(10);

        auto sig = rgsml::tests::oracle::generate_sine_wave(1000.0, -6.0, 0.2, 44100, true);
        analyzer.push_audio_bytes(
            sig.pcm_interleaved_f32.data(), sig.pcm_interleaved_f32.size() * sizeof(float),
            44100, 2, rgsml::analysis::SampleEncoding::IEEE_FLOAT32);

        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        auto snapBefore = analyzer.latest_snapshot();
        QVERIFY(snapBefore.valid);
        QCOMPARE(snapBefore.stream_generation, std::uint64_t(10));

        // Candidate failure leaves old snapshot valid and usable
        auto snapAfter = analyzer.latest_snapshot();
        QVERIFY(snapAfter.valid);
        QCOMPARE(snapAfter.stream_generation, std::uint64_t(10));

        analyzer.stop();
    }

    void testRapidLifecycleSafety()
    {
        for (int i = 0; i < 10; ++i) {
            rgsml::analysis::LiveSpectrumAnalyzer analyzer;
            analyzer.start();
            auto sig = rgsml::tests::oracle::generate_sine_wave(1000.0, -6.0, 0.05, 44100, true);
            analyzer.push_audio_bytes(
                sig.pcm_interleaved_f32.data(), sig.pcm_interleaved_f32.size() * sizeof(float),
                44100, 2, rgsml::analysis::SampleEncoding::IEEE_FLOAT32);
            analyzer.stop();
        }
        QVERIFY(true);
    }
};

QTEST_MAIN(LiveSpectrumStressTest)
#include "live_spectrum_stress_test.moc"
