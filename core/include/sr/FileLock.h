// SmartRoute V2.3 - FileLock.h
// Owner: N5. Khoa doc quyen LIEN TIEN TRINH (std::mutex khong du cho cac subprocess).
#pragma once
#include <string>

namespace sr {

// Windows: CreateFileW(lockPath, OPEN_ALWAYS) + LockFileEx(LOCKFILE_EXCLUSIVE_LOCK) tren byte 0.
// Linux/macOS: open(O_CREAT|O_RDWR, 0644) + flock(LOCK_EX).
// Constructor CHO den khi lay duoc khoa; loi he thong -> DataError. Destructor: Unlock roi dong,
// khong nem, KHONG xoa tep khoa. Khong sao chep, khong di chuyen.
class FileLock {
public:
    explicit FileLock(const std::string& lockPath);
    ~FileLock();
    FileLock(const FileLock&) = delete;
    FileLock& operator=(const FileLock&) = delete;
    FileLock(FileLock&&) = delete;
    FileLock& operator=(FileLock&&) = delete;

private:
#ifdef _WIN32
    void* handle_ = nullptr;  // HANDLE
#else
    int fd_ = -1;
#endif
};

}  // namespace sr
