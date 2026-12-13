// Private to the pinned SDL D3D12 backend. Never persist a live COM interface.
#ifndef ETCH_D3D12_CACHE_H
#define ETCH_D3D12_CACHE_H

#include <bcrypt.h>

typedef struct EtchPsoDigest {
    Uint8 bytes[32];
} EtchPsoDigest;

typedef struct EtchPsoDevice {
    Uint32 schema, vendor, device, subsystem, revision;
    LUID adapter;
    LARGE_INTEGER driver;
} EtchPsoDevice;

typedef struct EtchPsoCache {
    WCHAR directory[MAX_PATH];
    EtchPsoDevice identity;
} EtchPsoCache;

// Direct-mapped disk slots keep the store bounded without a directory scan or
// cross-process index. A collision can evict a record but cannot return it.
enum { ETCH_PSO_SLOTS = 512, ETCH_PSO_MAX_BYTES = 256 * 1024 };

typedef struct EtchPsoRecord {
    EtchPsoDigest checksum; // SHA-256 over the key followed by the opaque driver data
    EtchPsoDigest key;
} EtchPsoRecord;

static bool EtchPsoHash(const void *data, size_t size, EtchPsoDigest *digest)
{
    return size <= SDL_MAX_UINT32 &&
           BCRYPT_SUCCESS(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, (PUCHAR)data, (ULONG)size,
                                     digest->bytes, sizeof(digest->bytes)));
}

static void EtchPsoInit(EtchPsoCache *cache, ID3D12Device *device, const DXGI_ADAPTER_DESC1 *adapter,
                        LARGE_INTEGER driver, SDL_PropertiesID props)
{
    const char *root = SDL_GetStringProperty(props, "Etch.d3d12.cacheRoot", NULL);
    D3D12_FEATURE_DATA_SHADER_CACHE features;
    if (!root || SDL_HasProperty(props, SDL_PROP_GPU_DEVICE_CREATE_D3D12_AGILITY_SDK_PATH_STRING) ||
        SDL_HasProperty(props, SDL_PROP_GPU_DEVICE_CREATE_D3D12_AGILITY_SDK_VERSION_NUMBER) ||
        FAILED(ID3D12Device_CheckFeatureSupport(device, D3D12_FEATURE_SHADER_CACHE, &features, sizeof(features))) ||
        !(features.SupportFlags & D3D12_SHADER_CACHE_SUPPORT_SINGLE_PSO)) {
        return;
    }

    WCHAR path[MAX_PATH];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, root, -1, path, SDL_arraysize(path)) ||
        !path[0] || path[1] != L':' || (path[2] != L'\\' && path[2] != L'/') ||
        SDL_wcslcat(path, L"\\Etch.D3D12\\", SDL_arraysize(path)) + 32 >= SDL_arraysize(path)) {
        return;
    }
    if (!CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) {
        return;
    }
    SDL_wcslcpy(cache->directory, path, SDL_arraysize(cache->directory));
    cache->identity.schema = 1;
    cache->identity.vendor = adapter->VendorId;
    cache->identity.device = adapter->DeviceId;
    cache->identity.subsystem = adapter->SubSysId;
    cache->identity.revision = adapter->Revision;
    cache->identity.adapter = adapter->AdapterLuid;
    cache->identity.driver = driver;
}

// SDL zeroes the native descriptor and the blend entries. Etch draws using
// vertex IDs; decline layouts with pointer-bearing semantics rather than
// hashing an address. Root signature bytes include the resource layout.
static bool EtchPsoKey(const EtchPsoDevice *identity, const D3D12_GRAPHICS_PIPELINE_STATE_DESC *desc,
                       ID3DBlob *signature, EtchPsoDigest *key)
{
    struct {
        EtchPsoDevice identity;
        EtchPsoDigest vertex, pixel, root;
        D3D12_GRAPHICS_PIPELINE_STATE_DESC state;
    } input;
    if (desc->InputLayout.NumElements || desc->StreamOutput.NumEntries ||
        desc->HS.BytecodeLength || desc->DS.BytecodeLength || desc->GS.BytecodeLength) {
        return false;
    }
    SDL_zero(input);
    input.identity = *identity;
    input.state = *desc;
    input.state.pRootSignature = NULL;
    input.state.VS.pShaderBytecode = NULL;
    input.state.PS.pShaderBytecode = NULL;
    return EtchPsoHash(desc->VS.pShaderBytecode, desc->VS.BytecodeLength, &input.vertex) &&
           EtchPsoHash(desc->PS.pShaderBytecode, desc->PS.BytecodeLength, &input.pixel) &&
           EtchPsoHash(ID3D10Blob_GetBufferPointer(signature), ID3D10Blob_GetBufferSize(signature), &input.root) &&
           EtchPsoHash(&input, sizeof(input), key);
}

static EtchPsoRecord *EtchPsoLoad(const WCHAR *path, const EtchPsoDigest *key, D3D12_CACHED_PIPELINE_STATE *out)
{
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,
                              OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return NULL;
    }
    LARGE_INTEGER size;
    EtchPsoRecord *record = NULL;
    if (GetFileSizeEx(file, &size) && size.QuadPart > (LONGLONG)sizeof(*record) &&
        size.QuadPart <= (LONGLONG)(sizeof(*record) + ETCH_PSO_MAX_BYTES)) {
        DWORD count;
        EtchPsoDigest checksum;
        record = SDL_malloc(size.LowPart);
        if (record && ReadFile(file, record, size.LowPart, &count, NULL) && count == size.LowPart &&
            SDL_memcmp(&record->key, key, sizeof(*key)) == 0 &&
            EtchPsoHash(&record->key, count - sizeof(checksum), &checksum) &&
            SDL_memcmp(&record->checksum, &checksum, sizeof(checksum)) == 0) {
            out->pCachedBlob = record + 1;
            out->CachedBlobSizeInBytes = count - sizeof(*record);
        } else {
            SDL_free(record);
            record = NULL;
        }
    }
    CloseHandle(file);
    return record;
}

static void EtchPsoSave(const WCHAR *path, const EtchPsoDigest *key, ID3DBlob *blob)
{
    const size_t size = ID3D10Blob_GetBufferSize(blob);
    if (!size || size > ETCH_PSO_MAX_BYTES) {
        return;
    }
    const DWORD bytes = (DWORD)(sizeof(EtchPsoRecord) + size);
    EtchPsoRecord *record = SDL_malloc(bytes);
    if (!record) {
        return;
    }
    record->key = *key;
    SDL_memcpy(record + 1, ID3D10Blob_GetBufferPointer(blob), size);
    if (EtchPsoHash(&record->key, sizeof(*key) + size, &record->checksum)) {
        WCHAR temp[MAX_PATH];
        const size_t prefix = SDL_wcslcpy(temp, path, SDL_arraysize(temp));
        // Never share a temporary file between concurrent writers.
        if (SDL_swprintf(temp + prefix, SDL_arraysize(temp) - prefix, L".%08x.%08x.tmp",
                         (unsigned)GetCurrentProcessId(), (unsigned)GetCurrentThreadId()) != 22) {
            SDL_free(record);
            return;
        }
        HANDLE file = CreateFileW(temp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            DWORD written;
            bool complete = WriteFile(file, record, bytes, &written, NULL) && written == bytes;
            if (!CloseHandle(file) || !complete || !MoveFileExW(temp, path, MOVEFILE_REPLACE_EXISTING)) {
                DeleteFileW(temp);
            }
        }
    }
    SDL_free(record);
}

static HRESULT EtchPsoCreate(const EtchPsoCache *cache, ID3D12Device *device, ID3DBlob *signature,
                             D3D12_GRAPHICS_PIPELINE_STATE_DESC *desc, REFIID iid, ID3D12PipelineState **pipeline)
{
    EtchPsoDigest key;
    WCHAR path[MAX_PATH];
    EtchPsoRecord *record = NULL;
    bool cacheable = cache->directory[0] && EtchPsoKey(&cache->identity, desc, signature, &key);
    if (cacheable) {
        const unsigned slot = (key.bytes[0] | (key.bytes[1] << 8)) % ETCH_PSO_SLOTS;
        const size_t prefix = SDL_wcslcpy(path, cache->directory, SDL_arraysize(path));
        cacheable = SDL_swprintf(path + prefix, SDL_arraysize(path) - prefix, L"%03x.pso", slot) == 7;
        if (cacheable) {
            record = EtchPsoLoad(path, &key, &desc->CachedPSO);
        }
    }

    HRESULT res = ID3D12Device_CreateGraphicsPipelineState(device, desc, iid, (void **)pipeline);
    const bool hit = record && SUCCEEDED(res);
    if (record) {
        SDL_free(record);
        SDL_zero(desc->CachedPSO);
        // A cache hit is only a hint. The runtime or driver may reject it.
        if (FAILED(res) && SUCCEEDED(ID3D12Device_GetDeviceRemovedReason(device))) {
            res = ID3D12Device_CreateGraphicsPipelineState(
                device, desc, iid, (void **)pipeline);
        }
    }
    if (cacheable && !hit && SUCCEEDED(res)) {
        ID3DBlob *blob = NULL;
        if (SUCCEEDED(ID3D12PipelineState_GetCachedBlob(*pipeline, &blob)) && blob) {
            EtchPsoSave(path, &key, blob);
            ID3D10Blob_Release(blob);
        }
    }
    return res;
}

#endif
