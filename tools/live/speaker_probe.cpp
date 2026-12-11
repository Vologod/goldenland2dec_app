#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmreg.h>
#include <dsound.h>
#include <cstdio>

namespace {
using InitFn = int(__stdcall *)(int, int, unsigned, HWND);
using FreeFn = int(__stdcall *)();

struct Decoded {
    const char *config;
    const char *geometry;
};

Decoded decode(DWORD dare_enum) {
    switch (dare_enum) {
    case 0: return {"headphone", "-"};
    case 1: return {"5.1", "-"};
    case 2: return {"mono", "-"};
    case 3: return {"quad", "-"};
    case 4: return {"surround", "-"};
    case 5: return {"stereo", "generic"};
    case 6: return {"stereo", "min"};
    case 7: return {"stereo", "narrow"};
    case 8: return {"stereo", "wide"};
    case 9: return {"stereo", "max"};
    default: return {"unknown", "unknown"};
    }
}
} // namespace

int main() {
    HMODULE dare = LoadLibraryA("dare.dll");
    if (dare == nullptr) {
        std::printf("cannot load dare.dll (%lu)\n", static_cast<unsigned long>(GetLastError()));
        return 2;
    }
    auto init = reinterpret_cast<InitFn>(GetProcAddress(dare, "_DARE_Init@16"));
    auto free_fn = reinterpret_cast<FreeFn>(GetProcAddress(dare, "_DARE_Free@0"));
    auto get_config = reinterpret_cast<int(__stdcall *)(DWORD *)>(
        GetProcAddress(dare, "_DARE_GetSpeakerConfig@4"));
    if (init == nullptr || free_fn == nullptr || get_config == nullptr) {
        std::printf("missing dare exports\n");
        FreeLibrary(dare);
        return 2;
    }
    if (!init(0, 44100, 0, nullptr)) {
        std::printf("DARE_Init failed\n");
        FreeLibrary(dare);
        return 3;
    }
    DWORD dare_enum = 0;
    if (!get_config(&dare_enum)) {
        std::printf("DARE_GetSpeakerConfig failed\n");
        free_fn();
        FreeLibrary(dare);
        return 3;
    }
    const Decoded dec = decode(dare_enum);
    std::printf("speaker_config=0x%08lx dare_enum=%lu config=%s geometry=%s\n",
                static_cast<unsigned long>(dare_enum),
                static_cast<unsigned long>(dare_enum), dec.config, dec.geometry);
    free_fn();
    FreeLibrary(dare);
    return dec.config[0] != 'u' ? 0 : 4;
}
