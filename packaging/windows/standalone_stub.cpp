// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <compressapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#pragma comment(lib, "Cabinet.lib")
#pragma comment(lib, "Shell32.lib")

namespace {

constexpr uint32_t kFooterMagic = 0x5350494F; // 'OIPS'

#pragma pack(push, 1)
struct StandaloneFooter {
    uint64_t payloadOffset;
    uint64_t compressedSize;
    uint64_t uncompressedSize;
    uint32_t crc32;
    uint32_t magic;
};
#pragma pack(pop)

std::wstring toHex(uint32_t val)
{
    wchar_t buf[16];
    wsprintfW(buf, L"%08x", val);
    return buf;
}

uint32_t computeCrc32(const uint8_t *data, size_t len)
{
    static const uint32_t table[256] = {
        0x00000000, 0x77073096, 0xEE0E612C, 0x990951BA, 0x076DC419, 0x706AF48F, 0xE963A535, 0x9E6495A3,
        0x0EDB8832, 0x79DCB8A4, 0xE0D5E91E, 0x97D2D988, 0x09B64C2B, 0x7EB17CBD, 0xE7B82D07, 0x90BF1D91,
        0x1DB71064, 0x6AB020F2, 0xF3B97148, 0x84BE41DE, 0x1ADAD47D, 0x6DDDE4EB, 0xF4D4B551, 0x83D385C7,
        0x136C9856, 0x646BA8C0, 0xFD62F97A, 0x8A65C9EC, 0x14015C4F, 0x63066CD9, 0xFA0F3D63, 0x8D080DF5,
        0x3B6E20C8, 0x4C69105E, 0xD56041E4, 0xA2677172, 0x3C03E4D1, 0x4B04D447, 0xD20D85FD, 0xA50AB56B,
        0x35B5A8FA, 0x42B2986C, 0xDBBBC9D6, 0xACBCF940, 0x32D86CE3, 0x45DF5C75, 0xDCD60DCF, 0xABD13D59,
        0x26D930AC, 0x51DE003A, 0xC8D75180, 0xBFD06116, 0x21B4F4B5, 0x56B3C423, 0xCFBA9599, 0xB8BDA50F,
        0x2802B89E, 0x5F058808, 0xC60CD9B2, 0xB10BE924, 0x2F6F7C87, 0x58684C11, 0xC1611DAB, 0xB6662D3D,
        0x76DC4190, 0x01DB7106, 0x98D220BC, 0xEFD5102A, 0x71B18589, 0x06B6B51F, 0x9FBFE4A5, 0xE8B8D433,
        0x7807C9A2, 0x0F00F934, 0x9609A88E, 0xE10E9818, 0x7F6A0DBB, 0x086D3D2D, 0x91646C97, 0xE6635C01,
        0x6B6B51F4, 0x1C6C6162, 0x856530D8, 0xF262004E, 0x6C0695ED, 0x1B01A57B, 0x8208F4C1, 0xF50FC457,
        0x65B0D9C6, 0x12B7E950, 0x8BBEB8EA, 0xFCB9887C, 0x62DD1DDF, 0x15DA2D49, 0x8CD37CF3, 0xFBD44C65,
        0x4DB26158, 0x3AB551CE, 0xA3BC0074, 0xD4BB30E2, 0x4ADFA541, 0x3DD895D7, 0xA4D1C46D, 0xD3D6F4FB,
        0x4369E96A, 0x346ED9FC, 0xAD678846, 0xDA60B8D0, 0x44042D73, 0x33031DE5, 0xAA0A4C5F, 0xDD0D7CC9,
        0x5005713C, 0x270241AA, 0xBE0B1010, 0xC90C2086, 0x5768B525, 0x206F85B3, 0xB966D409, 0xCE61E49F,
        0x5EDEF90E, 0x29D9C998, 0xB0D09822, 0xC7D7A8B4, 0x59B33D17, 0x2EB40D81, 0xB7BD5C3B, 0xC0BA6CAD,
        0xEDB88320, 0x9ABFB3B6, 0x03B6E20C, 0x74B1D29A, 0xEAD54739, 0x9DD277AF, 0x04DB2615, 0x73DC1683,
        0xE3630B12, 0x94643B84, 0x0D6D6A3E, 0x7A6A5AA8, 0xE40ECF0B, 0x9309FF9D, 0x0A00AE27, 0x7D079EB1,
        0xF00F9344, 0x8708A3D2, 0x1E01F268, 0x6906C2FE, 0xF762575D, 0x806567CB, 0x196C3671, 0x6E6B06E7,
        0xFED41B76, 0x89D32BE0, 0x10DA7A5A, 0x67DD4ACC, 0xF9B9DF6F, 0x8EBEEFF9, 0x17B7BE43, 0x60B08ED5,
        0xD6D6A3E8, 0xA1D1937E, 0x38D8C2C4, 0x4FDFF252, 0xD1BB67F1, 0xA6BC5767, 0x3FB506DD, 0x48B2364B,
        0xD80D2BDA, 0xAF0A1B4C, 0x36034AF6, 0x41047A60, 0xDF60EFC3, 0xA867DF55, 0x316E8EEF, 0x4669BE79,
        0xCB61B38C, 0xBC66831A, 0x256FD2A0, 0x5268E236, 0xCC0C7795, 0xBB0B4703, 0x220216B9, 0x5505262F,
        0xC5BA3BBE, 0xB2BD0B28, 0x2BB45A92, 0x5CB36A04, 0xC2D7FFA7, 0xB5D0CF31, 0x2CD99E8B, 0x5BDEAE1D,
        0x9B64C2B0, 0xEC63F226, 0x756AA39C, 0x026D930A, 0x9C0906A9, 0xEB0E363F, 0x72076785, 0x05005713,
        0x95BF4A82, 0xE2B87A14, 0x7BB12BAE, 0x0CB61B38, 0x92D28E9B, 0xE5D5BE0D, 0x7CDCEFB7, 0x0BDBDF21,
        0x86D3D2D4, 0xF1D4E242, 0x68DDB3F8, 0x1FDA836E, 0x81BE16CD, 0xF6B9265B, 0x6FB077E1, 0x18B74777,
        0x88085AE6, 0xFF0F6A70, 0x66063BCA, 0x11010B5C, 0x8F659EFF, 0xF862AE69, 0x616BFFD3, 0x166CCF45,
        0xA00AE278, 0xD70DD2EE, 0x4E048354, 0x3903B3C2, 0xA7672661, 0xD06016F7, 0x4969474D, 0x3E6E77DB,
        0xAED16A4A, 0xD9D65ADC, 0x40DF0B66, 0x37D83BF0, 0xA9BCAE53, 0xDEBB9EC5, 0x47B2CF7F, 0x30B5FFE9,
        0xBDBDF21C, 0xCABAC28A, 0x53B39330, 0x24B4A3A6, 0xBAD03605, 0xCDD70693, 0x54DE5729, 0x23D967BF,
        0xB3667A2E, 0xC4614AB8, 0x5D681B02, 0x2A6F2B94, 0xB40BBE37, 0xC30C8EA1, 0x5A05DF1B, 0x2D02EF8D
    };
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc = (crc >> 8) ^ table[(crc ^ data[i]) & 0xFF];
    }
    return ~crc;
}

bool isSafeRelativePath(const std::wstring &relPath)
{
    if (relPath.empty() || relPath.size() > 240)
        return false;
    if (relPath.front() == L'\\' || relPath.front() == L'/')
        return false;
    if (relPath.find(L':') != std::wstring::npos)
        return false;
    if (relPath.find(L"..") != std::wstring::npos)
        return false;
    for (wchar_t ch : relPath) {
        if (ch < 0x20)
            return false;
    }
    return true;
}

bool ensureDirectoryRecursive(const std::wstring &dirPath)
{
    if (dirPath.empty())
        return false;
    DWORD attr = GetFileAttributesW(dirPath.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES) {
        if (attr & FILE_ATTRIBUTE_REPARSE_POINT)
            return false; // Reject NTFS junctions / symlinks (CWE-59)
        if (attr & FILE_ATTRIBUTE_DIRECTORY)
            return true;
    }

    size_t pos = dirPath.find_last_of(L"\\/");
    if (pos != std::wstring::npos && pos > 0) {
        std::wstring parent = dirPath.substr(0, pos);
        if (parent.back() != L':') {
            if (!ensureDirectoryRecursive(parent))
                return false;
        }
    }
    if (!CreateDirectoryW(dirPath.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return false;

    attr = GetFileAttributesW(dirPath.c_str());
    return (attr != INVALID_FILE_ATTRIBUTES) &&
           (attr & FILE_ATTRIBUTE_DIRECTORY) &&
           !(attr & FILE_ATTRIBUTE_REPARSE_POINT);
}

std::wstring getCacheBaseDir()
{
    wchar_t path[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path))) {
        return std::wstring(path) + L"\\OpenIPScanner\\StandaloneCache";
    }
    GetTempPathW(MAX_PATH, path);
    return std::wstring(path) + L"OpenIPScanner\\StandaloneCache";
}

void removeDirectoryRecursive(const std::wstring &dirPath)
{
    DWORD attr = GetFileAttributesW(dirPath.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY) || (attr & FILE_ATTRIBUTE_REPARSE_POINT))
        return;

    std::wstring searchPattern = dirPath + L"\\*";
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            std::wstring name = fd.cFileName;
            if (name == L"." || name == L"..")
                continue;
            std::wstring fullPath = dirPath + L"\\" + name;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
                    removeDirectoryRecursive(fullPath);
            } else {
                SetFileAttributesW(fullPath.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(fullPath.c_str());
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }
    RemoveDirectoryW(dirPath.c_str());
}

void cleanupLegacyCacheFolders(const std::wstring &cacheBaseDir)
{
    std::wstring searchPattern = cacheBaseDir + L"\\rt-*";
    WIN32_FIND_DATAW fd{};
    HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) {
                removeDirectoryRecursive(cacheBaseDir + L"\\" + fd.cFileName);
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }
}

bool isCacheValid(const std::wstring &readyMarker, const std::wstring &exePath, uint32_t expectedCrc32)
{
    if (GetFileAttributesW(exePath.c_str()) == INVALID_FILE_ATTRIBUTES)
        return false;

    HANDLE hReady = CreateFileW(readyMarker.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hReady == INVALID_HANDLE_VALUE)
        return false;

    char buf[32] = {0};
    DWORD bytesRead = 0;
    BOOL ok = ReadFile(hReady, buf, sizeof(buf) - 1, &bytesRead, nullptr);
    CloseHandle(hReady);
    if (!ok || bytesRead < 8)
        return false;

    std::wstring expectedHex = toHex(expectedCrc32);
    for (size_t i = 0; i < 8; ++i) {
        if ( static_cast<wchar_t>(buf[i]) != expectedHex[i])
            return false;
    }
    return true;
}

void writeCacheMarker(const std::wstring &readyMarker, uint32_t crc32)
{
    HANDLE hReady = CreateFileW(readyMarker.c_str(), GENERIC_WRITE, 0, nullptr,
                                CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hReady == INVALID_HANDLE_VALUE)
        return;

    std::wstring hex = toHex(crc32);
    char ascii[16] = {0};
    for (size_t i = 0; i < hex.size() && i < 15; ++i)
        ascii[i] = static_cast<char>(hex[i]);

    DWORD written = 0;
    WriteFile(hReady, ascii, static_cast<DWORD>(hex.size()), &written, nullptr);
    CloseHandle(hReady);
}

bool extractArchive(const uint8_t *data, size_t size, const std::wstring &targetDir)
{
    size_t offset = 0;
    if (size < sizeof(uint32_t))
        return false;

    uint32_t fileCount = *reinterpret_cast<const uint32_t *>(data + offset);
    offset += sizeof(uint32_t);

    if (fileCount > 4096)
        return false;

    for (uint32_t i = 0; i < fileCount; ++i) {
        if (size - offset < sizeof(uint32_t))
            return false;
        uint32_t pathChars = *reinterpret_cast<const uint32_t *>(data + offset);
        offset += sizeof(uint32_t);

        if (pathChars == 0 || pathChars > 240)
            return false;

        const size_t pathBytes = static_cast<size_t>(pathChars) * sizeof(wchar_t);
        if (size - offset < pathBytes + sizeof(uint64_t))
            return false;

        std::wstring relPath(reinterpret_cast<const wchar_t *>(data + offset), pathChars);
        offset += pathBytes;

        if (!isSafeRelativePath(relPath))
            return false;

        uint64_t fileSize = *reinterpret_cast<const uint64_t *>(data + offset);
        offset += sizeof(uint64_t);

        if (fileSize > size - offset)
            return false;

        std::wstring fullPath = targetDir + L"\\" + relPath;
        size_t slashPos = fullPath.find_last_of(L"\\/");
        if (slashPos != std::wstring::npos) {
            if (!ensureDirectoryRecursive(fullPath.substr(0, slashPos)))
                return false;
        }

        const DWORD existingAttr = GetFileAttributesW(fullPath.c_str());
        if (existingAttr != INVALID_FILE_ATTRIBUTES && (existingAttr & FILE_ATTRIBUTE_REPARSE_POINT))
            return false;

        HANDLE hOut = CreateFileW(fullPath.c_str(), GENERIC_WRITE, 0, nullptr,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hOut == INVALID_HANDLE_VALUE) {
            std::wstring oldPath = fullPath + L".old";
            DeleteFileW(oldPath.c_str());
            MoveFileExW(fullPath.c_str(), oldPath.c_str(), MOVEFILE_REPLACE_EXISTING);
            hOut = CreateFileW(fullPath.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hOut == INVALID_HANDLE_VALUE)
                return false;
        }

        const uint8_t *filePtr = data + offset;
        uint64_t remaining = fileSize;
        while (remaining > 0) {
            DWORD chunk = static_cast<DWORD>(remaining > 0x1000000 ? 0x1000000 : remaining);
            DWORD written = 0;
            if (!WriteFile(hOut, filePtr, chunk, &written, nullptr) || written != chunk) {
                CloseHandle(hOut);
                return false;
            }
            filePtr += written;
            remaining -= written;
        }
        CloseHandle(hOut);
        offset += static_cast<size_t>(fileSize);
    }
    return true;
}

bool readAtOffset(HANDLE hFile, uint64_t offset, void *buf, DWORD len)
{
    LARGE_INTEGER seekPos{};
    seekPos.QuadPart = static_cast<LONGLONG>(offset);
    if (!SetFilePointerEx(hFile, seekPos, nullptr, FILE_BEGIN))
        return false;

    uint8_t *out = static_cast<uint8_t *>(buf);
    DWORD totalRead = 0;
    while (totalRead < len) {
        DWORD got = 0;
        if (!ReadFile(hFile, out + totalRead, len - totalRead, &got, nullptr) || got == 0)
            return false;
        totalRead += got;
    }
    return true;
}

bool findStandaloneFooter(HANDLE hSelf, uint64_t totalFileBytes, StandaloneFooter &outFooter, uint64_t &outPayloadEnd)
{
    if (totalFileBytes < sizeof(StandaloneFooter))
        return false;

    auto tryReadFooterAt = [&](uint64_t candidateEnd) -> bool {
        if (candidateEnd < sizeof(StandaloneFooter) || candidateEnd > totalFileBytes)
            return false;
        StandaloneFooter cand{};
        if (!readAtOffset(hSelf, candidateEnd - sizeof(StandaloneFooter), &cand, sizeof(cand)))
            return false;
        if (cand.magic != kFooterMagic || cand.payloadOffset < 512 || cand.compressedSize == 0)
            return false;
        if (cand.payloadOffset > candidateEnd - sizeof(StandaloneFooter))
            return false;
        if (cand.compressedSize > candidateEnd - sizeof(StandaloneFooter) - cand.payloadOffset)
            return false;
        if (cand.payloadOffset + cand.compressedSize + sizeof(StandaloneFooter) != candidateEnd)
            return false;
        outFooter = cand;
        outPayloadEnd = candidateEnd;
        return true;
    };

    // Inspect PE IMAGE_DIRECTORY_ENTRY_SECURITY because Authenticode signatures are appended after the payload footer.
    IMAGE_DOS_HEADER dos{};
    if (totalFileBytes >= sizeof(IMAGE_DOS_HEADER) &&
        readAtOffset(hSelf, 0, &dos, sizeof(dos)) &&
        dos.e_magic == IMAGE_DOS_SIGNATURE &&
        dos.e_lfanew >= static_cast<LONG>(sizeof(IMAGE_DOS_HEADER))) {
        const uint64_t ntOffset = static_cast<uint64_t>(dos.e_lfanew);
        if (ntOffset + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER) + sizeof(WORD) <= totalFileBytes) {
            DWORD peSig = 0;
            IMAGE_FILE_HEADER fileHdr{};
            if (readAtOffset(hSelf, ntOffset, &peSig, sizeof(peSig)) &&
                peSig == IMAGE_NT_SIGNATURE &&
                readAtOffset(hSelf, ntOffset + sizeof(DWORD), &fileHdr, sizeof(fileHdr))) {
                const uint64_t optOffset = ntOffset + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER);
                WORD optMagic = 0;
                if (readAtOffset(hSelf, optOffset, &optMagic, sizeof(optMagic))) {
                    IMAGE_DATA_DIRECTORY secDir{};
                    bool hasSecDir = false;

                    if (optMagic == IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
                        constexpr size_t minOpt64 =
                            offsetof(IMAGE_OPTIONAL_HEADER64, DataDirectory) +
                            (IMAGE_DIRECTORY_ENTRY_SECURITY + 1) * sizeof(IMAGE_DATA_DIRECTORY);
                        if (fileHdr.SizeOfOptionalHeader >= minOpt64 && optOffset + minOpt64 <= totalFileBytes) {
                            IMAGE_OPTIONAL_HEADER64 opt64{};
                            if (readAtOffset(hSelf, optOffset, &opt64, static_cast<DWORD>(minOpt64)) &&
                                opt64.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_SECURITY) {
                                secDir = opt64.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY];
                                hasSecDir = true;
                            }
                        }
                    } else if (optMagic == IMAGE_NT_OPTIONAL_HDR32_MAGIC) {
                        constexpr size_t minOpt32 =
                            offsetof(IMAGE_OPTIONAL_HEADER32, DataDirectory) +
                            (IMAGE_DIRECTORY_ENTRY_SECURITY + 1) * sizeof(IMAGE_DATA_DIRECTORY);
                        if (fileHdr.SizeOfOptionalHeader >= minOpt32 && optOffset + minOpt32 <= totalFileBytes) {
                            IMAGE_OPTIONAL_HEADER32 opt32{};
                            if (readAtOffset(hSelf, optOffset, &opt32, static_cast<DWORD>(minOpt32)) &&
                                opt32.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_SECURITY) {
                                secDir = opt32.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY];
                                hasSecDir = true;
                            }
                        }
                    }

                    if (hasSecDir && secDir.VirtualAddress != 0 && secDir.Size != 0) {
                        const uint64_t secOffset = static_cast<uint64_t>(secDir.VirtualAddress);
                        const uint64_t secSize = static_cast<uint64_t>(secDir.Size);
                        if (secOffset < sizeof(StandaloneFooter) || secSize > totalFileBytes || secOffset > totalFileBytes - secSize)
                            return false;

                        for (uint64_t pad = 0; pad < 8; ++pad) {
                            if (secOffset < pad + sizeof(StandaloneFooter))
                                break;
                            if (pad > 0) {
                                uint8_t padBuf[8] = {0};
                                if (!readAtOffset(hSelf, secOffset - pad, padBuf, static_cast<DWORD>(pad)))
                                    return false;
                                bool allZero = true;
                                for (uint64_t i = 0; i < pad; ++i) {
                                    if (padBuf[i] != 0) {
                                        allZero = false;
                                        break;
                                    }
                                }
                                if (!allZero)
                                    break;
                            }
                            if (tryReadFooterAt(secOffset - pad))
                                return true;
                        }
                        return false;
                    }
                }
            }
        }
    }

    return tryReadFooterAt(totalFileBytes);
}

bool unpackPayloadToDir(HANDLE hSelf, const StandaloneFooter &footer, uint64_t payloadEndOffset, const std::wstring &targetDir)
{
    constexpr uint64_t kMaxPayloadBytes = 256ULL * 1024ULL * 1024ULL; // 256 MB cap
    if (footer.compressedSize == 0 || footer.compressedSize > kMaxPayloadBytes ||
        footer.uncompressedSize == 0 || footer.uncompressedSize > kMaxPayloadBytes) {
        return false;
    }

    LARGE_INTEGER selfFileSize{};
    if (!GetFileSizeEx(hSelf, &selfFileSize) || selfFileSize.QuadPart < static_cast<LONGLONG>(sizeof(StandaloneFooter)))
        return false;

    const uint64_t totalFileBytes = static_cast<uint64_t>(selfFileSize.QuadPart);
    if (payloadEndOffset > totalFileBytes || payloadEndOffset < sizeof(StandaloneFooter))
        return false;

    if (footer.payloadOffset < 512 ||
        footer.payloadOffset > payloadEndOffset - sizeof(StandaloneFooter) ||
        footer.compressedSize > payloadEndOffset - sizeof(StandaloneFooter) - footer.payloadOffset ||
        footer.payloadOffset + footer.compressedSize + sizeof(StandaloneFooter) != payloadEndOffset) {
        return false;
    }

    if (!ensureDirectoryRecursive(targetDir))
        return false;

    LARGE_INTEGER seekPos{};
    seekPos.QuadPart = static_cast<LONGLONG>(footer.payloadOffset);
    if (!SetFilePointerEx(hSelf, seekPos, nullptr, FILE_BEGIN))
        return false;

    std::vector<uint8_t> compressed(static_cast<size_t>(footer.compressedSize));
    size_t totalRead = 0;
    while (totalRead < compressed.size()) {
        DWORD chunk = static_cast<DWORD>(
            (compressed.size() - totalRead) > 0x1000000 ? 0x1000000 : (compressed.size() - totalRead));
        DWORD got = 0;
        if (!ReadFile(hSelf, compressed.data() + totalRead, chunk, &got, nullptr) || got == 0)
            return false;
        totalRead += got;
    }

    // Verify CRC32 integrity of the compressed payload before decompressing
    if (computeCrc32(compressed.data(), compressed.size()) != footer.crc32)
        return false;

    DECOMPRESSOR_HANDLE hDecomp = nullptr;
    if (!CreateDecompressor(COMPRESS_ALGORITHM_LZMS, nullptr, &hDecomp))
        return false;

    std::vector<uint8_t> uncompressed(static_cast<size_t>(footer.uncompressedSize));
    SIZE_T decompressedSize = 0;
    BOOL ok = Decompress(hDecomp, compressed.data(), compressed.size(),
                         uncompressed.data(), uncompressed.size(), &decompressedSize);
    CloseDecompressor(hDecomp);

    if (!ok || decompressedSize != uncompressed.size())
        return false;

    return extractArchive(uncompressed.data(), uncompressed.size(), targetDir);
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR lpCmdLine, int)
{
    // Mitigate DLL hijacking from current working directory (e.g., Downloads folder)
    SetDllDirectoryW(L"");
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);

    bool extractMode = false;
    bool quiet = false;
    std::wstring extractDir = L"OpenIPScanner-Extracted";

    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        for (int i = 1; i < argc; ++i) {
            const std::wstring arg = argv[i];
            if (arg == L"--quiet" || arg == L"-q") {
                quiet = true;
            } else if (arg == L"--extract" || arg == L"--standalone-extract") {
                extractMode = true;
                if (i + 1 < argc && argv[i + 1][0] != L'-') {
                    extractDir = argv[++i];
                }
            }
        }
        LocalFree(argv);
    }

    wchar_t selfPath[MAX_PATH * 4] = {0};
    if (!GetModuleFileNameW(nullptr, selfPath, MAX_PATH * 4))
        return 1;

    HANDLE hSelf = CreateFileW(selfPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hSelf == INVALID_HANDLE_VALUE)
        return 1;

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hSelf, &fileSize) || fileSize.QuadPart < static_cast<LONGLONG>(sizeof(StandaloneFooter))) {
        CloseHandle(hSelf);
        return 1;
    }

    StandaloneFooter footer{};
    uint64_t payloadEndOffset = 0;
    if (!findStandaloneFooter(hSelf, static_cast<uint64_t>(fileSize.QuadPart), footer, payloadEndOffset)) {
        CloseHandle(hSelf);
        if (!quiet) {
            MessageBoxW(nullptr, L"Standalone package integrity check failed (invalid footer).",
                        L"OpenIPScanner", MB_ICONERROR | MB_OK);
        }
        return 1;
    }

    // Support "--extract <target_dir>" so users can unpack the standalone bundle
    // to inspect, relink, or replace the dynamically linked LGPLv3 Qt libraries.
    if (extractMode) {
        bool ok = unpackPayloadToDir(hSelf, footer, payloadEndOffset, extractDir);
        CloseHandle(hSelf);
        if (ok) {
            if (!quiet) {
                MessageBoxW(nullptr,
                            (L"Successfully extracted standalone runtime files and shared libraries to:\n" + extractDir).c_str(),
                            L"OpenIPScanner Standalone Extractor",
                            MB_ICONINFORMATION | MB_OK);
            }
            return 0;
        } else {
            if (!quiet) {
                MessageBoxW(nullptr,
                            L"Failed to extract standalone runtime files.",
                            L"OpenIPScanner Standalone Extractor",
                            MB_ICONERROR | MB_OK);
            }
            return 1;
        }
    }

    const std::wstring runtimeDir = getCacheBaseDir();
    const std::wstring readyMarker = runtimeDir + L"\\.ready";
    const std::wstring exePath = runtimeDir + L"\\openipscanner.exe";

    // Serialize concurrent extractions across multiple processes using a named mutex
    const std::wstring mutexName = L"Local\\OpenIPScanner_StandaloneExtract";
    HANDLE hMutex = CreateMutexW(nullptr, FALSE, mutexName.c_str());
    if (hMutex)
        WaitForSingleObject(hMutex, 30000);

    ensureDirectoryRecursive(runtimeDir);
    cleanupLegacyCacheFolders(runtimeDir);

    if (!isCacheValid(readyMarker, exePath, footer.crc32)) {
        DeleteFileW(readyMarker.c_str());
        if (!unpackPayloadToDir(hSelf, footer, payloadEndOffset, runtimeDir)) {
            if (hMutex) {
                ReleaseMutex(hMutex);
                CloseHandle(hMutex);
            }
            CloseHandle(hSelf);
            if (!quiet) {
                MessageBoxW(nullptr, L"Failed to unpack standalone runtime payload.",
                            L"OpenIPScanner", MB_ICONERROR | MB_OK);
            }
            return 1;
        }
        writeCacheMarker(readyMarker, footer.crc32);
    }

    if (hMutex) {
        ReleaseMutex(hMutex);
        CloseHandle(hMutex);
    }

    CloseHandle(hSelf);

    std::wstring cmdLine = L"\"" + exePath + L"\"";
    if (lpCmdLine && lpCmdLine[0] != L'\0') {
        cmdLine += L" ";
        cmdLine += lpCmdLine;
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> mutableCmd(cmdLine.begin(), cmdLine.end());
    mutableCmd.push_back(L'\0');

    if (!CreateProcessW(exePath.c_str(), mutableCmd.data(), nullptr, nullptr, FALSE,
                        0, nullptr, runtimeDir.c_str(), &si, &pi)) {
        MessageBoxW(nullptr, L"Failed to launch OpenIPScanner runtime executable.",
                    L"OpenIPScanner", MB_ICONERROR | MB_OK);
        return 1;
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}
