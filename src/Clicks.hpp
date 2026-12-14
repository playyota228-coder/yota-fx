#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Samples.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <process.h>
#include <atomic>

namespace yota {

// One player per editor. The UI only posts the latest gesture. The worker owns
// the WinMM device and the PCM buffer, entirely outside the host's audio graph.
class ClickPlayer {
    static constexpr unsigned rate = 48000;
    using Samples = std::array<int16_t, rate / 20>; // 50 ms
    HANDLE wake = nullptr, worker = nullptr;
    std::atomic<bool> requested{false}, ready{false}, stopping{false};
    std::atomic<int> gesture{-1};

    static void render(Samples& pcm, Sample click, Style style, bool button) {
        constexpr double pitch[]{1.08, .92, .975, 1.02, 1.13, .88};
        const double step = double(sampleRatePCM) / rate * pitch[style] * (button ? 1.0 : 1.05);
        const double length = std::min(double(pcm.size()), double(click.size)/step);
        for (unsigned i = 0; i < pcm.size(); ++i) {
            const double fade = std::clamp((length-i-1)/192., 0., 1.);
            pcm[i] = static_cast<int16_t>(click.read(i*step) * fade * (button ? 1300 : 850));
        }
    }

    static unsigned __stdcall run(void* arg) {
        static_cast<ClickPlayer*>(arg)->play();
        return 0;
    }

    void play() {
        const Sample click = sample(105);
        HWAVEOUT out = nullptr;
        Samples pcm{};
        WAVEHDR header{};
        const WAVEFORMATEX format{WAVE_FORMAT_PCM, 1, rate, rate*2, 2, 16, 0};
        ULONGLONG next = 0;
        auto close = [&] {
            ready = false;
            if (!out) return;
            waveOutReset(out);
            while (waveOutUnprepareHeader(out, &header, sizeof(header)) == WAVERR_STILLPLAYING)
                Sleep(1);
            waveOutClose(out);
            out = nullptr;
        };

        while (WaitForSingleObject(wake, INFINITE) == WAIT_OBJECT_0 && !stopping) {
            if (!requested) {
                close();
                continue;
            }
            if (!out) {
                if (!click.size || waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
                    out = nullptr;
                    requested = false;
                    continue;
                }
                header = {};
                header.lpData = reinterpret_cast<LPSTR>(pcm.data());
                header.dwBufferLength = sizeof(pcm);
                if (waveOutPrepareHeader(out, &header, sizeof(header)) != MMSYSERR_NOERROR) {
                    requested = false;
                    close();
                    continue;
                }
                ready = true;
            }
            const int event = gesture.exchange(-1);
            if (event < 0 || !requested || stopping || GetTickCount64() < next) continue;
            // Never overwrite a block still owned by a slow device or queue a backlog.
            if (header.dwFlags & WHDR_INQUEUE) continue;
            render(pcm, click, Style(event / 2), event % 2 != 0);
            if (waveOutWrite(out, &header, sizeof(header)) != MMSYSERR_NOERROR) {
                requested = false;
                close();
            }
            next = GetTickCount64() + 56;
        }
        close();
    }

public:
    ClickPlayer() = default;
    ClickPlayer(const ClickPlayer&) = delete;
    ClickPlayer& operator=(const ClickPlayer&) = delete;
    ~ClickPlayer() {
        if (!worker) return;
        stopping = true;
        SetEvent(wake);
        WaitForSingleObject(worker, INFINITE);
        CloseHandle(worker);
        CloseHandle(wake);
    }
    bool enabled() const { return requested && ready; }
    void toggle() {
        if (!worker) {
            wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
            if (!wake) return;
            worker = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, run, this, 0, nullptr));
            if (!worker) {
                CloseHandle(wake);
                wake = nullptr;
                return;
            }
        }
        gesture = -1;
        requested = !requested;
        SetEvent(wake);
    }
    void tick(Style style, bool button) {
        if (!requested || unsigned(style) >= count) return;
        gesture = 2 * int(style) + int(button);
        SetEvent(wake);
    }
};

} // namespace yota
