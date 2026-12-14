#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "Styles.hpp"
#include <windows.h>
#include <mmsystem.h>
#include <process.h>
#include <atomic>

namespace yota {

// One player per editor. The UI only posts the latest gesture. The worker owns
// the WinMM device and the PCM buffer, entirely outside the host's audio graph.
class ClickPlayer {
    static constexpr unsigned rate = 48000;
    using Samples = std::array<int16_t, rate / 25>; // 40 ms
    HANDLE wake = nullptr, worker = nullptr;
    std::atomic<bool> requested{false}, ready{false}, stopping{false};
    std::atomic<int> gesture{-1};

    static void render(Samples& pcm, Style style, bool button) {
        constexpr double tau = 6.283185307179586;
        uint32_t seed = 0x85ac391bu;
        for (unsigned i = 0; i < pcm.size(); ++i) {
            const double t = double(i) / rate;
            const double phase = tau * t * (button ? 1.0 : 1.15);
            const double age = t * (button ? 1.0 : 1.32);
            double sample = 0.0;
            switch (style) {
            case Aero: { // Rising bubble with a glassy overtone.
                const double p = phase * (740 + 21000 * t);
                sample = (.8 * std::sin(p) + .2 * std::sin(2.1*p)) * std::exp(-135*age);
                break;
            }
            case Dream: // Soft music box fifth.
                sample = (.62 * std::sin(523*phase) + .38 * std::sin(784*phase))
                       * (1 - std::exp(-850*t)) * std::exp(-78*age);
                break;
            case Weird: // A warbling, quantized chirp.
                sample = std::round(6 * std::sin(410*phase + 2.4 * std::sin(137*phase)))
                       / 6 * std::exp(-150*age);
                break;
            case Synth: { // Rounded square pulse.
                const double p = phase * 330;
                sample = (.72 * std::sin(p) + .23 * std::sin(3*p) + .05 * std::sin(5*p))
                       * std::exp(-105*age);
                break;
            }
            case Breaks: { // Rim and a short, delayed hat.
                seed = 1664525u * seed + 1013904223u;
                const double noise = double(seed >> 16) / 32768.0 - 1;
                sample = (.65 * std::sin(940*phase) + .35 * noise) * std::exp(-270*age);
                if (age > .009) sample += .42 * noise * std::exp(-430*(age-.009));
                break;
            }
            case Vapor: // A low, detuned pair slowing like a tape stop.
                sample = (.55 * std::sin(phase * (392 - 4100*t))
                        + .45 * std::sin(phase * (381 - 4250*t))) * std::exp(-85*age);
                break;
            default: break;
            }
            const double fade = std::min({1.0, t * 2500, (pcm.size()-1-i) / 240.0});
            pcm[i] = static_cast<int16_t>(sample * fade * (button ? 960 : 640));
        }
    }

    static unsigned __stdcall run(void* arg) {
        static_cast<ClickPlayer*>(arg)->play();
        return 0;
    }

    void play() {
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
                if (waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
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
            render(pcm, Style(event / 2), event % 2 != 0);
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
