// Independent, Qt-free witness for Work A01/A02.
// Compile the actual SpscFrameRing translation unit with UBSan; no mock decoder.
#include <rgsml/analysis/spsc_ring.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>

using rgsml::analysis::AnalysisFrame;
using rgsml::analysis::SampleEncoding;
using rgsml::analysis::SpscFrameRing;

int main()
{
    const std::array<float,4> expected{0.25f,-0.5f,0.75f,-1.0f};
    const std::array<std::uint8_t,8> pcm16{0,0x20,0,0xc0,0,0x60,0,0x80};
    std::uint64_t cases=0;
    SpscFrameRing ring(8);
    const auto fail=[&](const char* reason) {
        std::cerr<<"PCM_UBSAN_FAIL "<<reason<<" completed_cases="<<cases<<'\n';
        return 1;
    };
    for(const auto encoding:{SampleEncoding::IEEE_FLOAT32,SampleEncoding::PCM16_LE}) {
        for(const auto channels:{std::uint8_t{1},std::uint8_t{2}}) {
            const std::size_t sampleBytes=encoding==SampleEncoding::IEEE_FLOAT32?4U:2U;
            const std::size_t bytes=2U*channels*sampleBytes;
            for(std::size_t offset=0;offset<8;++offset) {
                alignas(8) std::array<std::uint8_t,24> data{};
                std::memcpy(data.data()+offset,
                    encoding==SampleEncoding::IEEE_FLOAT32
                        ? static_cast<const void*>(expected.data())
                        : static_cast<const void*>(pcm16.data()),bytes);
                // All ordered compositions of two frames, with two empty
                // fragments at each boundary. No reliance on a reference decoder.
                const auto masks=std::uint32_t{1}<<(bytes-1U);
                for(std::uint32_t mask=0;mask<masks;++mask) {
                    ring.reset(8);
                    bool overflow=false;
                    std::size_t start=0,produced=0;
                    for(std::size_t end=1;end<=bytes;++end) {
                        if(end!=bytes && (mask&(std::uint32_t{1}<<(end-1U)))==0)continue;
                        produced+=ring.push_pcm_bytes(data.data()+offset+start,end-start,
                            48000,channels,encoding,7,9,overflow);
                        if(overflow)return fail("unexpected overflow");
                        for(int empty=0;empty<2;++empty) {
                            if(ring.push_pcm_bytes(nullptr,0,48000,channels,encoding,7,9,overflow)!=0
                                ||overflow)return fail("empty fragment");
                        }
                        start=end;
                    }
                    std::array<AnalysisFrame,2> frames{};
                    if(produced!=2||ring.pop_frames(frames.size(),frames.data())!=2
                        ||ring.available_frames()!=0)return fail("frame conservation");
                    for(std::size_t i=0;i<frames.size();++i) {
                        const auto& f=frames[i];
                        if(f.sample_l!=expected[i*channels]||
                            f.sample_r!=expected[i*channels+(channels==2?1U:0U)]||
                            f.sample_rate_hz!=48000||f.channel_count!=channels||
                            f.stream_generation!=7||f.analysis_epoch!=9)
                            return fail("sample or stream identity mismatch");
                    }
                    ++cases;
                }
            }
        }
    }
    // Explicit independent case count: 8*(2^15+2^7+2^7+2^3).
    if(cases!=264256U)return fail("case count");
    // Aligned start, then direct frame at +5 after partial completion:
    // exact Work A01 reproducer with no empty fragment masking alignment.
    alignas(8) std::array<std::uint8_t,16> aligned{};
    std::memcpy(aligned.data(),expected.data(),aligned.size());
    alignas(8) std::array<std::uint8_t,16> second{};
    std::memcpy(second.data(),aligned.data()+3,13);
    ring.reset(8);
    bool overflow=false;
    if(ring.push_pcm_bytes(aligned.data(),3,48000,2,SampleEncoding::IEEE_FLOAT32,7,9,overflow)!=0
        ||overflow)return fail("audit first fragment");
    if(ring.push_pcm_bytes(second.data(),13,48000,2,SampleEncoding::IEEE_FLOAT32,7,9,overflow)!=2
        ||overflow)return fail("audit second fragment");
    std::array<AnalysisFrame,2> result{};
    if(ring.pop_frames(2,result.data())!=2||result[0].sample_l!=expected[0]
        ||result[0].sample_r!=expected[1]||result[1].sample_l!=expected[2]
        ||result[1].sample_r!=expected[3])return fail("audit 3+13 parity");
    std::cout<<"PCM_UBSAN_PASS partitions="<<cases<<" aligned_3_plus_13=PASS\n";
    return 0;
}
