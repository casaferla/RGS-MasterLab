// Independent NON-FQ confounder witness. No product admission or repair.
#include "candidates.hpp"
#include "metrics.hpp"
#include <iostream>

int main()
{
    using namespace autoheal_m03;
    Case c; c.sample_rate=48000; c.channels=1;
    c.channels_pcm.assign(1,std::vector<double>(96000));
    auto fill=[&](double hz,bool quantized) {
        for(std::size_t i=0;i<c.channels_pcm[0].size();++i) {
            double x=0.5*std::sin(2*kPi*hz*static_cast<double>(i)/c.sample_rate);
            c.channels_pcm[0][i]=quantized?std::round(x*32767.)/32767.:x;
        }
    };
    fill(50.,false);
    std::cout<<"clean_50hz_dehum_score="<<candidate_dehum(c).score<<" REVIEW_ONLY_RESEARCH\n";
    fill(49.,false);
    std::cout<<"49hz_line_dehum_score="<<candidate_dehum(c).score<<" REVIEW_ONLY_RESEARCH\n";
    fill(25.,true);
    std::cout<<"clean_quantized_25hz_declip_score="<<candidate_declip(c).score<<" REVIEW_ONLY_RESEARCH\n";
    c.channels_pcm[0].resize(48001);
    fill(440.,false);
    for(auto& x:c.channels_pcm[0]) x+=0.025;
    c.channels_pcm[0].back()=-0.2;
    const auto dc=candidate_dc(c);
    std::cout<<"dc_short_tail_score="<<dc.score<<"\n";
    c.expected_events[static_cast<std::size_t>(Detector::Declick)]={{0.1,0.1,0,1.},{0.102,0.102,0,1.}};
    ScoreResult result;result.events={{0.101,0.101,0,1.},{0.102,0.102,1,1.}};
    const auto loc=evaluate_localization(c,Detector::Declick,result,Decision::ReviewOnly);
    std::cout<<"unique_channel_matches="<<loc.matched<<"/"<<loc.expected<<"\n";
    return dc.valid&&dc.score>0.006&&loc.matched==1&&loc.expected==2?0:1;
}
