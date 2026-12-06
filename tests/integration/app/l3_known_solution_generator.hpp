#pragma once
// Mission A test-only oracle generation. Never called by the search.
// Use the actual registered Product DSP, renderer and binary64 WAV
// codec. The blind replay receives only input and generated WAV paths.
#include "internal/l3_canonical_ordinary_additions.hpp"
#include <rgsml/audio/audio_buffer.hpp>
#include <rgsml/audio/wav_reader.hpp>
#include <rgsml/audio/wav_writer.hpp>
#include <rgsml/core/sha256.hpp>
#include <rgsml/platform/windows/windows_resource_reader.hpp>
#include <rgsml/platform/windows/windows_resource_writer.hpp>
#include <rgsml/render/render_preview.hpp>
#include <rgsml/render/render_request.hpp>
#include <QDebug>
#include <QFileInfo>
#include <QString>
#include <cmath>

namespace rgsml::tests::known_solution {
namespace can=app::l3_automatch::canonical;
namespace m10=app::l3_automatch::m10_frozen;

[[nodiscard]] inline std::optional<audio::AudioBuffer> decode(const QString& path) {
    const auto ref=platform::windows::WindowsResourceReader::make_read_reference(
        path.toUtf8().toStdString(),"known-solution-input.wav");
    if(!ref)return {};
    auto handle=platform::windows::WindowsResourceReader::open_read_only(*ref.value());
    if(!handle)return {};
    auto reader=audio::WavReader::open(std::move(*handle.value()));
    if(!reader)return {};
    const auto& info=(*reader.value())->info();
    if(info.audio_format().channel_layout()!=audio::ChannelLayout::STEREO_LR||
       info.frame_count().value()<=0)return {};
    auto pcm=audio::AudioBuffer::create(info.audio_format(),audio::FrameDomainId::SOURCE_PROCESSING_RATE,
        core::FrameIndex{0},info.frame_count());
    if(!pcm)return {};
    const auto read=(*reader.value())->read_frames(core::FrameIndex{0},pcm.value()->mutable_view());
    if(!read||*read.value()!=info.frame_count()||!(*reader.value())->close())return {};
    return std::move(*pcm.value());
}
[[nodiscard]] inline bool same_pcm(audio::AudioBufferView a,audio::AudioBufferView b) {
    if(a.format()!=b.format()||a.frame_count()!=b.frame_count()||
       a.absolute_range()!=b.absolute_range())return false;
    for(std::size_t c=0;c<a.format().channel_count();++c){
        const auto x=a.channel(c),y=b.channel(c);
        if(!x||!y||!std::equal(x.value()->begin(),x.value()->end(),y.value()->begin(),y.value()->end()))return false;
    }
    return true;
}
[[nodiscard]] inline bool legal_pcm(audio::AudioBufferView pcm) {
    for(std::size_t c=0;c<pcm.format().channel_count();++c){
        const auto channel=pcm.channel(c);
        if(!channel)return false;
        for(double sample:*channel.value())if(!std::isfinite(sample)||std::abs(sample)>1.0)return false;
    }
    return true; // sample peak only; independent TP/M11 gate still required
}
[[nodiscard]] inline bool generate(const QString& source,const QString& destination,const QString& caseName,
    std::uint32_t expectedRate) {
    const QFileInfo src(source),dst(destination);
    if(!src.isAbsolute()||!src.isFile()||!dst.isAbsolute()||dst.exists()||
       (caseName!="identity"&&caseName!="gain"&&caseName!="stereo"))return false;
    const auto prepared=decode(source);
    if(!prepared||prepared->view().format().sample_rate().value()!=expectedRate||
       !legal_pcm(prepared->view()))return false;
    auto reg=dsp::ModuleRegistry::create_dsp_package_v1();
    if(!reg)return false;
    auto dynamic=dsp::ModuleRegistry::with_dynamic_eq_offline(std::move(*reg.value()));
    if(!dynamic)return false;
    auto transient=dsp::ModuleRegistry::with_transient_shaper_offline(std::move(*dynamic.value()));
    if(!transient)return false;
    auto p2=dsp::ModuleRegistry::with_streaming_true_peak_automatch(std::move(*transient.value()));
    if(!p2)return false;
    const auto registry=std::make_shared<const dsp::ModuleRegistry>(std::move(*p2.value()));
    if(!can::ordinary_streaming_registry_complete(*registry))return false;
    auto empty=dsp::ProcessingChain::create(*registry,{dsp::ProcessingStage::MASTER,dsp::ChainSegment::MANUAL});
    if(!empty)return false;
    auto chain=std::move(*empty.value());
    std::vector<dsp::ModuleExecutionBinding> bindings;
    if(caseName!="identity"){
        const auto uuid=core::Uuid::parse("e9300000-0000-4000-8000-000000000001");
        if(!uuid)return false;
        const auto instance=dsp::ModuleInstanceId::from_uuid(*uuid.value());
        if(!instance)return false;
        std::optional<dsp::ModuleParameterPayload> payload;
        std::size_t family=0;
        if(caseName=="gain"){
            const auto gain=dsp::GainParameters::create(-2.0);
            if(!gain)return false;
            payload=*gain.value();
        }else{
            const auto stereo=dsp::StereoMsParameters::create(0.0,-2.0);
            if(!stereo)return false;
            payload=*stereo.value();family=5;
        }
        const can::OrdinaryAddition add{0U,*instance.value(),std::string(can::slot_types[family]),*payload};
        auto staged=can::stage_ordinary_additions(registry,chain,bindings,
            std::span<const can::OrdinaryAddition>{&add,1});
        if(!staged)return false;
        chain=std::move(staged->chain);bindings=std::move(staged->bindings);
    }
    const auto identity=m10::exact_native_graph_content(chain,bindings,*registry);
    const auto block=core::FrameCount::create(4096);
    if(!identity||!block)return false;
    const auto request=render::RenderRequest::create(prepared->view(),prepared->view().absolute_range(),
        chain,bindings,*block.value());
    if(!request)return false;
    const auto rendered=render::render_preview(*request.value(),*registry);
    if(!rendered||!legal_pcm(rendered.value()->view())||
       same_pcm(prepared->view(),rendered.value()->view())!=(caseName=="identity"))return false;
    const auto outref=platform::windows::WindowsResourceWriter::make_write_reference(
        destination.toUtf8().toStdString(),"known-solution-reference.wav");
    if(!outref)return false;
    auto out=platform::windows::WindowsResourceWriter::open_create_new(*outref.value());
    if(!out)return false;
    const auto view=rendered.value()->view();
    auto writer=audio::WavWriter::open(std::move(*out.value()),
        {view.format(),view.frame_count(),audio::WavSampleFormat::IEEE_F64});
    if(!writer||!(*writer.value())->write_frames(view)||!(*writer.value())->finalize()||
       !(*writer.value())->close())return false;
    const auto readback=decode(destination);
    if(!readback||!same_pcm(view,readback->view()))return false;
    const auto digest=core::sha256_hex(std::as_bytes(std::span{*identity}));
    qInfo("Known solution generated: case=%s graph=%s frames=%lld rate=%u exact_readback=1",
        qPrintable(caseName),digest.c_str(),static_cast<long long>(view.frame_count().value()),expectedRate);
    return true;
}
} // namespace rgsml::tests::known_solution
