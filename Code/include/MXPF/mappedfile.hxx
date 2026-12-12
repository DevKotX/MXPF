// Copyright (c) 2026 DevKotX
#pragma once

#include <cstddef>
#include <string>

#include <MXPF/error.hxx>
#include <MXPF/export.hxx>

namespace MXPF {
    enum class MapAccess {
        ReadOnly,   // mapping is read-only
        ReadWrite,  // changes are written back to the file
    };

    /// A file mapped into memory. Move-only. An empty file maps to size() == 0 and data() == nullptr.
    /// Available when MXPF_HAS_MMAP is defined.
    class MXPF_API MappedFile {
        private:
            void* data_ = nullptr;
            std::size_t size_ = 0;
            bool writable_ = false;
        public:
            MappedFile() noexcept = default;
            MappedFile(MappedFile&& other) noexcept;
            MappedFile& operator=(MappedFile&& other) noexcept;
            MappedFile(const MappedFile&) = delete;
            MappedFile& operator=(const MappedFile&) = delete;
            ~MappedFile();

            static Result<MappedFile> open(const std::string& path, MapAccess access = MapAccess::ReadOnly);

            const void* data() const noexcept { return data_; }
            /// nullptr unless the file was opened with MapAccess::ReadWrite.
            void* writable_data() const noexcept { return writable_ ? data_ : nullptr; }
            std::size_t size() const noexcept { return size_; }

            /// Flushes changes to disk (ReadWrite mappings).
            Result<void> sync();
            Result<void> close();
    };

}  // namespace mxpf