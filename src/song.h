#pragma once
// A surprise (not in the README, changelog or listing): switching Deshrouded on and off 10 times within 6 s plays
// greeneye\deshrouded\voice\song.wav ("I can see clearly now, the Shroud is gone"), once a minute at most, at the
// game's Master Volume x Player Voice (user_settings.json beside the character saves), through waveOut the way
// Quick Deposit's song plays. [Deshrouded] NoFun=true turns it off.
#include <mmsystem.h>
#include "adpcm.h"
#pragma comment(lib, "winmm.lib")

namespace song {

constexpr int kToggles = 10;
constexpr ULONGLONG kWindowMs = 6000, kCooldownMs = 60000;
ULONGLONG times[kToggles]{};
int count = 0;
ULONGLONG sangAt = 0;

std::vector<uint8_t> ReadAll(const std::wstring& path, size_t max) {
    std::vector<uint8_t> data;
    FILE* f = nullptr;
    if (!_wfopen_s(&f, path.c_str(), L"rb") && f) {
        data.resize(max);
        data.resize(fread(data.data(), 1, data.size(), f));
        fclose(f);
    }
    return data;
}

// The folder of the newest characterN.ksd: user_settings.json lives beside it.
std::wstring SaveFolder() {
    std::vector<std::wstring> dirs;
    wchar_t steam[MAX_PATH];
    DWORD size = sizeof(steam);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, steam, &size) == ERROR_SUCCESS) {
        const std::wstring userdata = std::wstring(steam) + L"\\userdata";
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((userdata + L"\\*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.')
                    dirs.push_back(userdata + L"\\" + fd.cFileName + L"\\1203620\\remote");
            while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    wchar_t profile[MAX_PATH];
    if (GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH)) dirs.push_back(std::wstring(profile) + L"\\Saved Games\\Enshrouded");
    std::wstring best;
    ULONGLONG bestAt = 0;
    for (const std::wstring& dir : dirs) {
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW((dir + L"\\character*.ksd").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) continue;
        do {
            const ULONGLONG at = (ULONGLONG(fd.ftLastWriteTime.dwHighDateTime) << 32) | fd.ftLastWriteTime.dwLowDateTime;
            if (at > bestAt) bestAt = at, best = dir + L"\\";
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return best;
}

// Master Volume x Player Voice (values quoted: "0", "1", or a float's bits in hex); 1 when unreadable.
float Gain() {
    const std::wstring folder = SaveFolder();
    if (folder.empty()) return 1.0f;
    std::vector<uint8_t> raw = ReadAll(folder + L"user_settings.json", 32768);
    const std::string text(raw.begin(), raw.end());
    auto value = [&](const char* key) {
        const size_t at = text.find(key);
        if (at == std::string::npos) return 1.0f;
        const size_t open = text.find('"', text.find(':', at + strlen(key)));
        if (open == std::string::npos) return 1.0f;
        const size_t close = text.find('"', open + 1);
        if (close == std::string::npos) return 1.0f;
        const std::string token = text.substr(open + 1, close - open - 1);
        float v = 1.0f;
        if (token.size() == 8 && token.find_first_not_of("0123456789abcdefABCDEF") == std::string::npos) {
            const uint32_t bits = static_cast<uint32_t>(strtoul(token.c_str(), nullptr, 16));
            memcpy(&v, &bits, sizeof(v));
        } else {
            v = static_cast<float>(atof(token.c_str()));
        }
        return std::isfinite(v) ? (std::min)((std::max)(v, 0.0f), 1.0f) : 1.0f;
    };
    return value("\"masterVolume\"") * value("\"voiceVolume\"");
}

// 16-bit mono PCM (44-byte header) through waveOut. Samples on the process heap and no callback, so a hot reload
// mid-song unloads nothing the sound still needs.
void Play(const std::vector<uint8_t>& wav, float gain) {
    static HWAVEOUT out = nullptr;
    static WAVEHDR header{};
    if (out) { // the last one, long over (cooldown)
        waveOutReset(out);
        waveOutUnprepareHeader(out, &header, sizeof(header));
        waveOutClose(out);
        HeapFree(GetProcessHeap(), 0, header.lpData);
        out = nullptr;
    }
    uint32_t rate;
    memcpy(&rate, wav.data() + 24, 4);
    const size_t bytes = wav.size() - 44;
    auto* samples = static_cast<int16_t*>(HeapAlloc(GetProcessHeap(), 0, bytes));
    if (!samples) return;
    memcpy(samples, wav.data() + 44, bytes);
    for (size_t i = 0; i < bytes / 2; ++i) samples[i] = static_cast<int16_t>(samples[i] * gain);
    WAVEFORMATEX format{WAVE_FORMAT_PCM, 1, rate, rate * 2, 2, 16, 0};
    if (waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        HeapFree(GetProcessHeap(), 0, samples);
        out = nullptr;
        return;
    }
    header = {};
    header.lpData = reinterpret_cast<LPSTR>(samples);
    header.dwBufferLength = static_cast<DWORD>(bytes);
    if (waveOutPrepareHeader(out, &header, sizeof(header)) != MMSYSERR_NOERROR || waveOutWrite(out, &header, sizeof(header)) != MMSYSERR_NOERROR)
        Log("song: could not play");
}

void Sing(const std::wstring& modDir) {
    std::vector<uint8_t> file = ReadAll(modDir + L"voice\\song.wav", 4 << 20);
    std::vector<uint8_t> wav = adpcm::ToPcm(file.data(), file.size());
    if (wav.size() <= 44) {
        Log("song: voice\\song.wav missing");
        return;
    }
    const float gain = Gain();
    Log("song (volume %.2f)", gain);
    if (gain > 0.001f) Play(wav, gain);
}

// Every F7 switch (game thread).
void Toggled(const std::wstring& modDir) {
    if (g_noFun) return;
    const ULONGLONG now = GetTickCount64();
    if (count == kToggles) memmove(times, times + 1, sizeof(times) - sizeof(times[0])), --count;
    times[count++] = now;
    if (count < kToggles || now - times[0] > kWindowMs || (sangAt && now - sangAt < kCooldownMs)) return;
    sangAt = now;
    count = 0;
    Sing(modDir);
}

} // namespace song
