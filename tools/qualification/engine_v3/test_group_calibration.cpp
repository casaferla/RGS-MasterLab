#include "engine_v3/group_calibration.hpp"
#include <cassert>
#ifdef NDEBUG
#error V3 group calibration tests require active assertions
#endif
using namespace rgsml::app::l3_automatch::engine_v3;
Fingerprint id(unsigned v){Fingerprint f{};f[0]=static_cast<std::uint8_t>(v);return f;}
int main(){
    const FeatureKey feature{1U,2U,Quantity::decibels};
    GroupCalibrationProtocol protocol{
        {id(1),id(2),id(3),id(4),feature,48000U,2U,Support::approximate_local_model},
        id(5),7500U};
    const auto c=CohortSplit::calibration,h=CohortSplit::held_out;
    // Four source-group maxima (1,2,3,4), with a duplicated *group*
    // window (not a duplicated observation) to avoid weighting by windows.
    std::vector<GroupResidualRow> rows{{id(10),id(21),id(4),c,1.0},
        {id(11),id(22),id(4),c,2.0},{id(12),id(23),id(4),c,3.0},
        {id(13),id(24),id(4),c,4.0},{id(13),id(25),id(4),c,0.0},
        {id(14),id(26),id(5),h,2.5},{id(15),id(27),id(5),h,3.5}};
    auto result=summarize_group_residuals(protocol,rows);
    assert(result&&result->calibration_groups==4U&&result->calibration_rows==5U);
    assert(result->held_out_groups==2U&&result->held_out_rows==2U);
    assert(result->observed_calibration_quantile==3.0&&result->calibration_maximum==4.0);
    assert(result->held_out_maximum==3.5&&result->held_out_group_hits==1U);
    std::reverse(rows.begin(),rows.end());
    result=summarize_group_residuals(protocol,rows);assert(result&&result->held_out_group_hits==1U);
    auto bad=rows;bad[0].group=id(13);assert(!summarize_group_residuals(protocol,bad));
    bad=rows;bad[0].observation=bad[1].observation;assert(!summarize_group_residuals(protocol,bad));
    bad=rows;bad[0].population=id(4);assert(!summarize_group_residuals(protocol,bad));
    bad=rows;bad[0].absolute_error=-1.0;assert(!summarize_group_residuals(protocol,bad));
    protocol.quantile_basis_points=10000U;
    result=summarize_group_residuals(protocol,rows);
    assert(result&&result->observed_calibration_quantile==4.0&&result->held_out_group_hits==2U);
    protocol.quantile_basis_points=0U;assert(!summarize_group_residuals(protocol,rows));
    protocol.quantile_basis_points=7500U;
    const PredictionContext ctx{id(6),id(7),id(3),id(8),id(9),id(16),48000U,1024U,2U,1U,3U};
    const Prediction p{ctx,id(17),id(2),prediction_contract_version,
        {feature,Support::approximate_local_model,Refusal::none,2.0,{}}};
    LocalMeasurement m{ctx,id(17),id(18),id(19),feature,3.5};
    const auto row=group_residual_row(protocol,p,m,h,id(14),id(28));
    assert(row&&row->population==id(5)&&row->absolute_error==1.5);
    m.candidate_graph=id(99);assert(!group_residual_row(protocol,p,m,h,id(14),id(28)));
}
