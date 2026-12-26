#pragma once
#include <string>
#include <vector>
#include <cwctype>

inline std::wstring uppercase(std::wstring text) {
    for (auto &ch : text) ch = wchar_t(std::towupper(ch));
    return text;
}

enum class Room { Other, Office, Lounge };

struct Display {
    std::wstring name, path, gdi;
    Room room = Room::Other;
    int width = 0, height = 0;
    double hz = 0;
    bool primary = false, cloned = false;
    bool hdrKnown = false, supported = false, restricted = false, enabled = false, active = false;
    int vrr = -1;
    bool amd = false;
    const wchar_t *syncSource() const {
        return amd ? L"AMD FreeSync Gaming" : L"NVAPI bIsDisplayInVRRMode";
    }
};
std::vector<Display> displays();
std::wstring setPrimary(const Display &target);
std::wstring validatePrimary(const Display &target);
std::wstring setHdr(const Display &target, bool enabled);
struct VideoMode {
    int width=0, height=0, hz=0; // Zero preserves the current setting.
    bool operator==(const VideoMode &) const = default;
};
std::vector<VideoMode> availableModes(const Display &);
std::wstring configureMode(const Display &,VideoMode,bool apply);
bool modeMatches(const Display &,VideoMode);
void rememberWindows(const std::wstring &display);
void forgetWindows();
std::wstring gatherWindows(const std::wstring &restore = {});

struct Output {
    std::wstring id, name;
    int channels = 0;
    bool current = false;
};
std::vector<Output> outputs();
std::wstring setOutput(const std::wstring &id);
std::wstring setChannels(const std::wstring &id, int channels);
std::wstring checkChannels(const std::wstring &id, int channels);
