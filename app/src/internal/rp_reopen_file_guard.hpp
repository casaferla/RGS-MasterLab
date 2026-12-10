#pragma once
#include <rgsml/platform/windows/windows_resource_reader.hpp>
#include <QDir>
#include <QStringDecoder>
#include <QByteArrayView>
#include <memory>
#include <utility>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace rgsml::app::internal {
// Windows-only read stability for a prospective archive/SOURCE pair.
// Hold ordinary read access, deny concurrent write/delete opens. Recheck
// the path's resolved identity before use. This is not a general OS
// immutability guarantee (e.g. preexisting writable memory mappings).
// No file mutation, copy, DSP or registry authority.
class RpReopenFileGuard final {
public:
    using Ptr=std::shared_ptr<const RpReopenFileGuard>;
    RpReopenFileGuard(const RpReopenFileGuard&)=delete;
    RpReopenFileGuard& operator=(const RpReopenFileGuard&)=delete;
    ~RpReopenFileGuard(){
#if defined(_WIN32)
        if(handle_!=INVALID_HANDLE_VALUE)::CloseHandle(handle_);
#endif
    }
    [[nodiscard]] static Ptr acquire(const core::ResourceReference& resource) {
#if defined(_WIN32)
        if(resource.provider_id()!=platform::windows::WindowsResourceReader::provider_id()||
           !resource.permissions().can_read()||resource.permissions().can_write())return {};
        const auto& locator=resource.locator();
        QStringDecoder decoder{QStringDecoder::Utf8};
        const QString path=decoder.decode(QByteArrayView{locator.data(),static_cast<qsizetype>(locator.size())});
        if(decoder.hasError()||path.contains(QChar::Null)||path.size()<3||
           !path.at(0).isLetter()||path.at(1)!=QLatin1Char(':')||
           path.at(2)!=QLatin1Char('/')||path!=QDir::cleanPath(path))return {};
        // Allocate before opening so allocation failure cannot leak a handle.
        auto result=std::shared_ptr<RpReopenFileGuard>(new RpReopenFileGuard(QDir::toNativeSeparators(path)));
        result->handle_=open(result->path_);
        if(result->handle_==INVALID_HANDLE_VALUE||
           !::GetFileInformationByHandle(result->handle_,&result->identity_)||
           (result->identity_.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))return {};
        return result;
#else
        (void)resource;
        return {};
#endif
    }
    [[nodiscard]] bool current()const noexcept {
#if defined(_WIN32)
        if(handle_==INVALID_HANDLE_VALUE)return false;
        BY_HANDLE_FILE_INFORMATION live{},named{};
        if(!::GetFileInformationByHandle(handle_,&live))return false;
        const auto probe=open(path_);
        if(probe==INVALID_HANDLE_VALUE)return false;
        const bool ok=::GetFileInformationByHandle(probe,&named)!=FALSE;
        ::CloseHandle(probe);
        return ok&&matches(live)&&matches(named);
#else
        return false;
#endif
    }
private:
#if defined(_WIN32)
    explicit RpReopenFileGuard(QString path):path_(std::move(path)){}
    static HANDLE open(const QString& path)noexcept {
        return ::CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()),GENERIC_READ,
            FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    }
    bool matches(const BY_HANDLE_FILE_INFORMATION& value)const noexcept {
        return value.dwVolumeSerialNumber==identity_.dwVolumeSerialNumber&&
            value.nFileIndexHigh==identity_.nFileIndexHigh&&value.nFileIndexLow==identity_.nFileIndexLow&&
            value.nFileSizeHigh==identity_.nFileSizeHigh&&value.nFileSizeLow==identity_.nFileSizeLow&&
            ::CompareFileTime(&value.ftLastWriteTime,&identity_.ftLastWriteTime)==0;
    }
    QString path_;
    HANDLE handle_{INVALID_HANDLE_VALUE};
    BY_HANDLE_FILE_INFORMATION identity_{};
#endif
};
} // namespace rgsml::app::internal
