// Copyright (c) 2026 DevKotX
#ifndef _FILE_OFFSET_BITS
  #define _FILE_OFFSET_BITS 64
#endif

#include <MXPF/mappedfile.hxx>

#include <sys/mman.h>

#include <cstdint>
#include <utility>

#include <MXPF/file.hxx>

#include "internal.hxx"

namespace MXPF {

    MappedFile::MappedFile(MappedFile&& other) noexcept : data_(other.data_), size_(other.size_), writable_(other.writable_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.writable_ = false;
    }

    MappedFile& MappedFile::operator=(MappedFile&& other) noexcept {
        if (this != &other) {
            close();
            data_ = other.data_;
            size_ = other.size_;
            writable_ = other.writable_;
            other.data_ = nullptr;
            other.size_ = 0;
            other.writable_ = false;
        }
        return *this;
    }

    MappedFile::~MappedFile() { close(); }

    Result<MappedFile> MappedFile::open(const std::string& path, MapAccess access) {
        const bool writable = access == MapAccess::ReadWrite;
        Result<File> opened =
            File::open(path, writable ? (OpenFlags::Read | OpenFlags::Write) : OpenFlags::Read);
        if (!opened.ok()) return opened.error();
        File file = std::move(opened).value();

        Result<std::uint64_t> length = file.size();
        if (!length.ok()) return length.error();
        if (length.value() > SIZE_MAX) {
            return Error(ErrorCode::OutOfMemory, "file is too large to map");
        }

        MappedFile mapped;
        mapped.writable_ = writable;
        if (length.value() == 0) return mapped;  // mmap() rejects zero-length mappings

        const std::size_t size = static_cast<std::size_t>(length.value());
        const int prot = writable ? (PROT_READ | PROT_WRITE) : PROT_READ;
        const int flags = writable ? MAP_SHARED : MAP_PRIVATE;
        void* address = ::mmap(nullptr, size, prot, flags, file.native_handle(), 0);
        if (address == MAP_FAILED) return detail::last_error();

        mapped.data_ = address;
        mapped.size_ = size;
        return mapped;  // the file descriptor is closed here; the mapping stays valid
    }

    Result<void> MappedFile::sync() {
        if (data_ == nullptr) return {};
        if (::msync(data_, size_, MS_SYNC) != 0) return detail::last_error();
        return {};
    }

    Result<void> MappedFile::close() {
        if (data_ == nullptr) return {};
        void* address = data_;
        const std::size_t size = size_;
        data_ = nullptr;
        size_ = 0;
        if (::munmap(address, size) != 0) return detail::last_error();
        return {};
    }

}  // namespace mxpf