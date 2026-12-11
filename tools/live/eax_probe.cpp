#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define INITGUID
#include <windows.h>
#include <mmreg.h>
#include <dsound.h>
#include <cstdio>
#include <cstring>

#ifndef KSPROPERTY_SUPPORT_GET
#define KSPROPERTY_SUPPORT_GET 1
#define KSPROPERTY_SUPPORT_SET 2
#endif

namespace {
GUID read_guid(HMODULE module, DWORD rva) {
    GUID guid{};
    std::memcpy(&guid, reinterpret_cast<const unsigned char *>(module) + rva, sizeof(guid));
    return guid;
}
void report(const char *name, IKsPropertySet *set, const GUID &guid, ULONG id) {
    if (set == nullptr) {
        std::printf("%s id=%lu no IKsPropertySet\n", name, id);
        return;
    }
    DWORD support = 0;
    const HRESULT hr = set->QuerySupport(guid, id, &support);
    std::printf("%s id=%lu hr=0x%08lx support=0x%08lx set=%d get=%d\n", name, id,
                static_cast<unsigned long>(hr), static_cast<unsigned long>(support),
                (support & KSPROPERTY_SUPPORT_SET) != 0,
                (support & KSPROPERTY_SUPPORT_GET) != 0);
}
} // namespace

int main() {
    HMODULE dare = LoadLibraryA("dare.dll");
    if (dare == nullptr) {
        std::printf("cannot load dare.dll (%lu)\n", static_cast<unsigned long>(GetLastError()));
        return 2;
    }
    const GUID guid1 = read_guid(dare, 0x24290);
    const GUID guid2 = read_guid(dare, 0x242a0);
    IDirectSound8 *ds = nullptr;
    if (FAILED(DirectSoundCreate8(nullptr, &ds, nullptr)) || ds == nullptr) {
        std::printf("DirectSoundCreate8 failed\n");
        return 2;
    }
    ds->SetCooperativeLevel(GetDesktopWindow(), DSSCL_PRIORITY);
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = 44100;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 2;
    format.nAvgBytesPerSec = 44100 * 2;
    DSBUFFERDESC desc{};
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DSBCAPS_CTRL3D | DSBCAPS_STATIC;
    desc.dwBufferBytes = 4096;
    desc.lpwfxFormat = &format;
    IDirectSoundBuffer *secondary = nullptr;
    if (FAILED(ds->CreateSoundBuffer(&desc, &secondary, nullptr)) || secondary == nullptr) {
        std::printf("CreateSoundBuffer(secondary 3D) failed\n");
        ds->Release();
        return 2;
    }
    IDirectSound3DBuffer *buffer3d = nullptr;
    const HRESULT qi3d = secondary->QueryInterface(IID_IDirectSound3DBuffer,
                                                   reinterpret_cast<void **>(&buffer3d));
    std::printf("QueryInterface(IDirectSound3DBuffer) hr=0x%08lx\n",
                static_cast<unsigned long>(qi3d));
    IKsPropertySet *set = nullptr;
    const HRESULT qi = buffer3d != nullptr
                           ? buffer3d->QueryInterface(IID_IKsPropertySet,
                                                      reinterpret_cast<void **>(&set))
                           : E_NOINTERFACE;
    std::printf("QueryInterface(IKsPropertySet) hr=0x%08lx\n",
                static_cast<unsigned long>(qi));
    report("guid1", set, guid1, 1);
    report("guid1", set, guid1, 0xb);
    report("guid1", set, guid1, 2);
    report("guid1", set, guid1, 5);
    report("guid1", set, guid1, 6);
    report("guid2", set, guid2, 4);
    if (set != nullptr) set->Release();
    if (buffer3d != nullptr) buffer3d->Release();
    secondary->Release();
    ds->Release();
    FreeLibrary(dare);
    return 0;
}
