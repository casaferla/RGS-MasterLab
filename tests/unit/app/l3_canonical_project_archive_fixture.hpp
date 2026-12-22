#pragma once
#ifdef _WIN32
#include <rgsml/project/project_repository.hpp>
#include <rgsml/platform/windows/windows_resource_reader.hpp>
#include <rgsml/platform/windows/windows_resource_writer.hpp>
#include <QFileInfo>
#include <QString>

namespace rgsml::tests::canonical_test {
[[nodiscard]] inline core::Result<project::ProjectSnapshot> reopen(const QString& path) {
    const auto utf8=path.toUtf8().toStdString();
    const auto name=QFileInfo{path}.fileName().toUtf8().toStdString();
    const auto ref=platform::windows::WindowsResourceReader::make_read_reference(utf8,name);
    if(!ref)return core::Result<project::ProjectSnapshot>::failure(*ref.error());
    auto reader=platform::windows::WindowsResourceReader::open_read_only(*ref.value());
    if(!reader)return core::Result<project::ProjectSnapshot>::failure(*reader.error());
    return project::ProjectRepository::open(std::move(*reader.value()));
}
[[nodiscard]] inline core::Status save(const QString& path,const project::ProjectSnapshot& snapshot) {
    const auto utf8=path.toUtf8().toStdString();
    const auto name=QFileInfo{path}.fileName().toUtf8().toStdString();
    const auto ref=platform::windows::WindowsResourceWriter::make_write_reference(utf8,name);
    if(!ref)return core::Status::failure(*ref.error());
    auto writer=platform::windows::WindowsResourceWriter::open_create_new(*ref.value());
    if(!writer)return core::Status::failure(*writer.error());
    return project::ProjectRepository::save_create_new(snapshot,std::move(*writer.value()),[utf8,name]() {
        auto r=platform::windows::WindowsResourceReader::make_read_reference(utf8,name);
        if(!r)return core::Result<std::unique_ptr<core::IResourceReader>>::failure(*r.error());
        auto reader=platform::windows::WindowsResourceReader::open_read_only(*r.value());
        if(!reader)return core::Result<std::unique_ptr<core::IResourceReader>>::failure(*reader.error());
        return core::Result<std::unique_ptr<core::IResourceReader>>::success(std::move(*reader.value()));
    });
}
} // namespace rgsml::tests::canonical_test
#endif
