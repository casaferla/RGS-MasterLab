#include <rgsml/analysis/dehum_h1.hpp>
#include <rgsml/analysis/fft.hpp>
#include <rgsml/analysis/hann.hpp>
#include <rgsml/analysis/log_binning.hpp>
#include <rgsml/analysis/psd.hpp>
#include <rgsml/analysis/smoothing.hpp>
#include <rgsml/analysis/spectrum_config.hpp>
#include <rgsml/analysis/spsc_ring.hpp>

#include <QTest>

#include <atomic>
#include <limits>
#include <cmath>
#include <complex>
#include <numbers>

class RgsmlAnalysisTest : public QObject {
    Q_OBJECT

private slots:
    void dehumH1DescriptiveSupportAndRefusal()
    {
        constexpr std::size_t n = 1024;
        constexpr double fs = 48000.0;
        constexpr double f = fs * 2.0 / static_cast<double>(n);
        std::vector<double> pcm(n);
        for (std::size_t i = 0; i < n; ++i) {
            pcm[i] = 0.25 * std::cos(2.0 * std::numbers::pi * 2.0 *
                                      static_cast<double>(i) / static_cast<double>(n));
        }
        const auto original = pcm;
        const std::vector<double> frequencies{f, f + 1.0, fs * 30.0 / static_cast<double>(n)};
        const auto measured = rgsml::analysis::observe_dehum_h1(pcm, 17, fs, n, frequencies);
        QVERIFY(measured.has_value());
        QCOMPARE(measured->absolute_begin, std::size_t(17));
        QCOMPARE(measured->frame_count, n);
        QCOMPARE(measured->bin_spacing_hz, fs / static_cast<double>(n));
        QCOMPARE(measured->bins.size(), frequencies.size());
        QCOMPARE(measured->bins[1].requested_hz, f + 1.0);
        QCOMPARE(measured->bins[1].measured_bin_hz, f);
        QCOMPARE(measured->bins[0].one_sided_psd, measured->bins[1].one_sided_psd);
        const double expected = 0.25 * 0.25 * static_cast<double>(n) / (3.0 * fs);
        QVERIFY(std::abs(measured->bins[0].one_sided_psd - expected) < 1e-12);
        QVERIFY(measured->bins[2].one_sided_psd < 1e-20);
        QVERIFY(pcm == original);
        std::atomic<bool> cancelled{true};
        QVERIFY(!rgsml::analysis::observe_dehum_h1(pcm, 17, fs, n, frequencies, &cancelled));
        const std::vector<double> invalid{fs / 2.0};
        QVERIFY(!rgsml::analysis::observe_dehum_h1(pcm, 17, fs, n, invalid));
        QVERIFY(!rgsml::analysis::observe_dehum_h1(pcm, 17, fs, n - 1, frequencies));
        pcm[0] = std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!rgsml::analysis::observe_dehum_h1(pcm, 17, fs, n, frequencies));
    }

    void testStandardRateConfigs()
    {
        auto cfg44 = rgsml::analysis::SpectrumConfig::compute(44100, 2);
        QCOMPARE(cfg44.window_size, std::size_t(7497));
        QCOMPARE(cfg44.fft_size, std::size_t(8192));
        QCOMPARE(cfg44.hop_size, std::size_t(1874));

        auto cfg48 = rgsml::analysis::SpectrumConfig::compute(48000, 2);
        QCOMPARE(cfg48.window_size, std::size_t(8160));
        QCOMPARE(cfg48.fft_size, std::size_t(8192));
        QCOMPARE(cfg48.hop_size, std::size_t(2040));

        auto cfg88 = rgsml::analysis::SpectrumConfig::compute(88200, 2);
        QCOMPARE(cfg88.window_size, std::size_t(14994));
        QCOMPARE(cfg88.fft_size, std::size_t(16384));
        QCOMPARE(cfg88.hop_size, std::size_t(3748));

        auto cfg96 = rgsml::analysis::SpectrumConfig::compute(96000, 2);
        QCOMPARE(cfg96.window_size, std::size_t(16320));
        QCOMPARE(cfg96.fft_size, std::size_t(16384));
        QCOMPARE(cfg96.hop_size, std::size_t(4080));
    }

    void testHannWindowMath()
    {
        const std::size_t N = 100;
        auto h = rgsml::analysis::HannWindow::create(N);
        QCOMPARE(h.window.size(), N);
        QCOMPARE(h.window[0], 0.0);

        // Check periodic Hann symmetry and mid-point
        const double mid = 0.5 - 0.5 * std::cos((2.0 * std::numbers::pi * 50.0) / 100.0);
        QCOMPARE(h.window[50], mid);

        double expectedSumW = 0.0;
        double expectedSumW2 = 0.0;
        for (double w : h.window) {
            expectedSumW += w;
            expectedSumW2 += w * w;
        }
        QCOMPARE(h.sum_w, expectedSumW);
        QCOMPARE(h.sum_w2, expectedSumW2);
    }

    void testPsdScaling()
    {
        std::vector<std::complex<double>> fft = {
            {10.0, 0.0}, {2.0, 0.0}, {2.0, 0.0}, {2.0, 0.0}, {4.0, 0.0}, {2.0, 0.0}, {2.0, 0.0}, {2.0, 0.0}
        };
        std::vector<double> psd;
        const double Fs = 1000.0;
        const double sumW2 = 10.0;

        rgsml::analysis::compute_onesided_psd(fft, Fs, sumW2, psd);

        QCOMPARE(psd.size(), std::size_t(5));
        // DC (k=0): |X|^2 / (Fs * sumW2) = 100 / 10000 = 0.01
        QCOMPARE(psd[0], 0.01);
        // Positive interior (k=1): 2 * |X|^2 / (Fs * sumW2) = 2 * 4 / 10000 = 0.0008
        QCOMPARE(psd[1], 0.0008);
        // Nyquist (k=4): |X|^2 / (Fs * sumW2) = 16 / 10000 = 0.0016
        QCOMPARE(psd[4], 0.0016);
    }

    void testTriangularFrequencySmoothing()
    {
        std::vector<double> in = {1.0, 2.0, 3.0, 4.0};
        std::vector<double> out(4);

        rgsml::analysis::smooth_frequency_triangular(in, out);

        // Endpoints renormalized at 0.75:
        // out[0] = (0.50*1 + 0.25*2) / 0.75 = 1.0 / 0.75 = 1.333333...
        QCOMPARE(out[0], 1.0 / 0.75);
        // out[1] = 0.25*1 + 0.50*2 + 0.25*3 = 0.25 + 1.0 + 0.75 = 2.0
        QCOMPARE(out[1], 2.0);
        // out[2] = 0.25*2 + 0.50*3 + 0.25*4 = 0.50 + 1.50 + 1.00 = 3.0
        QCOMPARE(out[2], 3.0);
        // out[3] = (0.25*3 + 0.50*4) / 0.75 = 2.75 / 0.75 = 3.666666...
        QCOMPARE(out[3], 2.75 / 0.75);
    }

    void testTemporalSmoothingRecurrenceAndFreshRestart()
    {
        rgsml::analysis::TemporalSmoother smoother;
        smoother.configure(1874, 44100, 1);

        std::vector<double> newP = {10.0};
        std::vector<double> state = {0.0};

        // Fresh restart -> state directly initialized from newP without fading in from -90 dB
        smoother.process(newP, state, true);
        QCOMPARE(state[0], 10.0);

        // Attack recurrence: pNew (20.0) > pPrev (10.0)
        newP[0] = 20.0;
        smoother.process(newP, state, false);
        const double dt = 1874.0 / 44100.0;
        const double alphaAttack = std::exp(-dt / 0.060);
        const double expectedAttack = alphaAttack * 10.0 + (1.0 - alphaAttack) * 20.0;
        QCOMPARE(state[0], expectedAttack);

        // Release recurrence: pNew (5.0) < pPrev
        newP[0] = 5.0;
        const double prevVal = state[0];
        smoother.process(newP, state, false);
        const double alphaRelease = std::exp(-dt / 0.250);
        const double expectedRelease = alphaRelease * prevVal + (1.0 - alphaRelease) * 5.0;
        QCOMPARE(state[0], expectedRelease);
    }

    void testSpscRingFloat32AndPcm16()
    {
        rgsml::analysis::SpscFrameRing ring(100);
        bool overflow = false;
        std::vector<float> f32In = {0.5f, -0.5f, 0.25f, -0.25f};
        std::size_t pushed = ring.push_pcm_bytes(
            f32In.data(), f32In.size() * sizeof(float),
            44100, 2, rgsml::analysis::SampleEncoding::IEEE_FLOAT32, 1, 1, overflow);

        QCOMPARE(pushed, std::size_t(2));
        QVERIFY(!overflow);
        QCOMPARE(ring.available_frames(), std::size_t(2));

        rgsml::analysis::AnalysisFrame frames[2];
        std::size_t popped = ring.pop_frames(2, frames);

        QCOMPARE(popped, std::size_t(2));
        QCOMPARE(frames[0].sample_l, 0.5f);
        QCOMPARE(frames[0].sample_r, -0.5f);
        QCOMPARE(frames[0].stream_generation, std::uint64_t(1));
        QCOMPARE(frames[0].analysis_epoch, std::uint64_t(1));

        // Test PCM16 including exact -32768 -> -1.0f
        std::vector<std::int16_t> pcm16In = {-32768, 32767, 0, 16384};
        pushed = ring.push_pcm_bytes(
            pcm16In.data(), pcm16In.size() * sizeof(std::int16_t),
            48000, 2, rgsml::analysis::SampleEncoding::PCM16_LE, 2, 5, overflow);

        QCOMPARE(pushed, std::size_t(2));
        QVERIFY(!overflow);
        popped = ring.pop_frames(2, frames);
        QCOMPARE(popped, std::size_t(2));
        QCOMPARE(frames[0].sample_l, -1.0f);
        QCOMPARE(frames[0].sample_rate_hz, std::uint32_t(48000));
        QCOMPARE(frames[0].stream_generation, std::uint64_t(2));
        QCOMPARE(frames[0].analysis_epoch, std::uint64_t(5));
    }

    void testPartialFrameRemainderDiscardOnIdentityChange()
    {
        rgsml::analysis::SpscFrameRing ring(100);
        bool overflow = false;

        // Push partial frame (3 bytes of Float32 stereo which requires 8 bytes)
        std::uint8_t partialBytes[3] = {1, 2, 3};
        ring.push_pcm_bytes(
            partialBytes, 3,
            44100, 2, rgsml::analysis::SampleEncoding::IEEE_FLOAT32, 1, 1, overflow);

        QCOMPARE(ring.available_frames(), std::size_t(0));

        // Push new generation -> remainder must be discarded clean, no mixing
        std::vector<float> f32In = {0.75f, 0.75f};
        ring.push_pcm_bytes(
            f32In.data(), f32In.size() * sizeof(float),
            44100, 2, rgsml::analysis::SampleEncoding::IEEE_FLOAT32, 2, 2, overflow);

        QCOMPARE(ring.available_frames(), std::size_t(1));
        rgsml::analysis::AnalysisFrame frame;
        ring.pop_frames(1, &frame);
        QCOMPARE(frame.sample_l, 0.75f);
        QCOMPARE(frame.stream_generation, std::uint64_t(2));
    }

    void testOverflowFlagReporting()
    {
        rgsml::analysis::SpscFrameRing ring(4); // tiny capacity: max 3 writable frames
        bool overflow = false;

        std::vector<float> f32In(20, 0.1f); // 10 frames > capacity
        std::size_t pushed = ring.push_pcm_bytes(
            f32In.data(), f32In.size() * sizeof(float),
            44100, 2, rgsml::analysis::SampleEncoding::IEEE_FLOAT32, 1, 100, overflow);

        QCOMPARE(pushed, std::size_t(3));
        QVERIFY(overflow); // SpscFrameRing correctly flagged capacity overflow to caller
    }
};

QTEST_MAIN(RgsmlAnalysisTest)
#include "rgsml_analysis_test.moc"
