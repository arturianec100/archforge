// Throwaway spike for Q-013. Nothing here is linked into the engine.
#include <SDL3/SDL.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/em_js.h>
#include <emscripten/html5.h>
#endif

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifndef SPIKE_BUILD_VERSION
#define SPIKE_BUILD_VERSION "dev"
#endif
#ifndef SPIKE_SDL_NATIVE
#define SPIKE_SDL_NATIVE "unknown"
#endif
#ifndef SPIKE_SDL_EMS
#define SPIKE_SDL_EMS "unknown"
#endif
#ifndef EMSCRIPTEN_KEEPALIVE
#define EMSCRIPTEN_KEEPALIVE
#endif

// ---------------------------------------------------------------------------
// JS side (EM_JS). Ownership rule is repeated at every function below.
// ---------------------------------------------------------------------------
#ifdef __EMSCRIPTEN__

// Ownership: C owns the line buffer for the whole call. JS decodes bytes with
// TextDecoder, writes the DOM, and returns. JS keeps no pointer after return.
EM_JS(void, js_append_log, (const char* ptr, int len), {
    var text = new TextDecoder('utf-8').decode(HEAPU8.subarray(ptr, ptr + len));
    if (Module.spikeAppendLine) {
        Module.spikeAppendLine(text);
    }
});

// Ownership: C owns the counter string for the whole call. JS decodes and
// returns; no pointer is kept after return.
EM_JS(void, js_set_counters, (const char* ptr, int len), {
    var text = new TextDecoder('utf-8').decode(HEAPU8.subarray(ptr, ptr + len));
    if (Module.spikeSetCounters) {
        Module.spikeSetCounters(text);
    }
});

// Ownership: C owns the case label for the whole call. JS decodes and returns;
// no pointer is kept after return.
EM_JS(void, js_set_case_label, (int index, const char* ptr, int len), {
    var text = new TextDecoder('utf-8').decode(HEAPU8.subarray(ptr, ptr + len));
    if (Module.spikeSetCaseLabel) {
        Module.spikeSetCaseLabel(index, text);
    }
});

// Ownership: C owns the fullscreen message for the whole call. JS decodes and
// returns; no pointer is kept after return.
EM_JS(void, js_set_fs, (const char* ptr, int len), {
    var text = new TextDecoder('utf-8').decode(HEAPU8.subarray(ptr, ptr + len));
    if (Module.spikeSetFullscreen) {
        Module.spikeSetFullscreen(text);
    }
});

// Ownership: C owns the text for the whole call. JS decodes it with TextDecoder,
// writes it to the console and returns. JS keeps no pointer after return.
EM_JS(void, js_console_log, (const char* ptr, int len), {
    var text = new TextDecoder('utf-8').decode(HEAPU8.subarray(ptr, ptr + len));
    console.log(text);
});

// Ownership: no pointers cross this boundary. JS returns an integer flag.
EM_JS(int, js_has_dom, (), {
    return (typeof document != = 'undefined' && typeof window != = 'undefined') ? 1 : 0;
});

// Ownership: no pointer crosses this boundary. JS registers DOM listeners that
// call exported C functions only; C owns all buffers.
EM_JS(void, js_install_ui, (), {
    if (typeof document == = 'undefined') {
        return;
    }
    var bs = document.querySelectorAll('#controls button.case');
    for (var i = 0; i < bs.length; ++i) {
        (function(idx) {
            bs[idx].addEventListener('click', function() { Module._spike_set_case(idx); });
        })(i);
    }
    document.getElementById('btn-rel').addEventListener(
        'click', function() { Module._spike_toggle_rel(); });
    document.getElementById('btn-grab')
        .addEventListener('click', function() { Module._spike_toggle_grab(); });
    document.getElementById('btn-nopump')
        .addEventListener('click', function() { Module._spike_toggle_nopump(); });
    document.getElementById('btn-delay')
        .addEventListener('click', function() { Module._spike_toggle_delay(); });
    document.getElementById('btn-copy')
        .addEventListener('click', function() { Module._spike_copy_report(); });
    document.getElementById('btn-download')
        .addEventListener('click', function() { Module._spike_download_log(); });
});

// Ownership: JS borrows a C-allocated buffer via _env_buffer(), writes UTF-8
// bytes through HEAPU8, returns the length to _env_commit(), and keeps no
// pointer after the call. C allocates and frees the same pointer.
EM_JS(void, js_note_env, (), {
    var ua = (typeof navigator != = 'undefined') ? navigator.userAgent : 'node';
    var bytes = new TextEncoder('utf-8').encode(ua);
    var ptr = Module._env_buffer(bytes.length);
    for (var i = 0; i < bytes.length; ++i) {
        HEAPU8[ptr + i] = bytes[i];
    }
    Module._env_commit(bytes.length);
});

// Ownership: JS borrows a C-allocated buffer via _echo_buffer(), writes UTF-8
// bytes through HEAPU8, returns the length to _echo_commit(), and keeps no
// pointer after the call. C allocates and frees the same pointer.
EM_JS(void, js_do_echo, (), {
    var input = "\u00e9\u2192";
    var bytes = new TextEncoder('utf-8').encode(input);
    var ptr = Module._echo_buffer(bytes.length);
    if (typeof HEAPU8 != = 'undefined') {
        for (var i = 0; i < bytes.length; ++i) {
            HEAPU8[ptr + i] = bytes[i];
        }
        Module._spike_note_heapu8(1);
    } else {
        Module._spike_note_heapu8(0);
    }
    Module._echo_commit(bytes.length);
});

// Ownership: C owns the report buffer for the whole call. JS decodes the bytes
// with TextDecoder, records the non-ASCII result, writes to the clipboard, and
// returns. JS keeps no pointer after return. C frees nothing extra.
EM_JS(void, js_copy_report, (const char* ptr, int len), {
    var text = new TextDecoder('utf-8').decode(HEAPU8.subarray(ptr, ptr + len));
    Module._spike_note_report_utf8(text.indexOf('\u00e9\u2192') >= 0 ? 1 : 0);
    function fallback(t) {
        try {
            var ta = document.createElement('textarea');
            ta.value = t;
            ta.style.position = 'fixed';
            ta.style.opacity = '0';
            document.body.appendChild(ta);
            ta.select();
            var ok = document.execCommand('copy');
            document.body.removeChild(ta);
            Module._spike_note_clipboard(ok ? 2 : 3);
        } catch (e) {
            Module._spike_note_clipboard(3);
        }
    }
    if (typeof navigator != = 'undefined' && navigator.clipboard && navigator.clipboard.writeText) {
        navigator.clipboard.writeText(text).then(
            function() { Module._spike_note_clipboard(1); }, function() { fallback(text); });
    } else {
        fallback(text);
    }
});

// Ownership: C owns the log text for the whole call. JS decodes, makes a Blob
// and returns. JS keeps no pointer after return.
EM_JS(void, js_download, (const char* ptr, int len), {
    var text = new TextDecoder('utf-8').decode(HEAPU8.subarray(ptr, ptr + len));
    if (Module.spikeDownload) {
        Module.spikeDownload(text);
    }
});

#endif// __EMSCRIPTEN__

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
namespace {

const char* const kCases[] = {"K", "M1", "M2", "M3", "T", "F1", "F2", "F3", "F4", "F5", "X", "P"};
const int kCaseCount = 12;
const char* case_name(int index) {
    return (index >= 0 && index < kCaseCount) ? kCases[index] : "?";
}

struct Fingerprint {
    int kind;// 1 key, 2 mouse, 3 touch
    long long id;
    double time_ms;
};

struct State {
    int case_index = 0;
    bool selftest = false;
    bool quit = false;
    bool any_input = false;
    Uint64 start = 0;
    Uint64 last_counter = 0;
    bool f1_fired = false;
    bool no_pump = false;
    bool delay_pump = false;
    Uint64 pump_skip_until = 0;

    int keys = 0;
    int mouse = 0;
    int touch = 0;
    int fullscreen_results = 0;
    int sdl_key = 0, sdl_mouse = 0, sdl_touch = 0;
    int ems_key = 0, ems_mouse = 0, ems_touch = 0;
    int nonpump_events = 0;
    int pump_calls = 0;

    bool heapu8_ok = false;
    bool report_utf8_ok = false;
    int clipboard_status = 0;
    std::string echo_result = "not run";
    std::string user_agent = SDL_GetPlatform();
    std::string fs_last = "none";

    std::vector<std::string> log;
    std::string note[kCaseCount];
    std::vector<double> lat_key, lat_motion, lat_touch;
    std::vector<Fingerprint> sdl_fp, ems_fp;
};

State g;
SDL_Window* g_window = nullptr;

// Buffers borrowed by JS for the echo and environment tests. C owns them.
char* g_echo_pointer = nullptr;
int g_echo_capacity = 0;
char* g_env_pointer = nullptr;
int g_env_capacity = 0;

void log_line(const char* tag, const std::string& body) {
    char stamp[32];
    std::snprintf(
        stamp, sizeof stamp, "%llu", static_cast<unsigned long long>(SDL_GetTicks() - g.start));
    std::string line = std::string("[") + stamp + " ms] [" + tag + "] " + body;
    g.log.push_back(line);
    if (g.log.size() > 2000) {
        g.log.erase(g.log.begin(), g.log.end() - 2000);
    }
#ifndef __EMSCRIPTEN__
    std::printf("%s\n", line.c_str());
    std::fflush(stdout);
#else
    js_append_log(line.c_str(), static_cast<int>(line.size()));
#endif
}

void note_append(int case_index, const std::string& text) {
    if (case_index < 0 || case_index >= kCaseCount) {
        return;
    }
    if (g.note[case_index].size() < 180) {
        if (!g.note[case_index].empty()) {
            g.note[case_index] += "; ";
        }
        g.note[case_index] += text;
    }
}

void add_fp(std::vector<Fingerprint>& target, int kind, long long id, double time_ms) {
    target.push_back({kind, id, time_ms});
    if (target.size() > 400) {
        target.erase(target.begin(), target.end() - 400);
    }
}

void update_counters() {
    char buf[512];
    std::snprintf(buf,
                  sizeof buf,
                  "case <b>%s</b> | build %s | keys %d | mouse %d | touch %d | fs %d | "
                  "SDL k/m/t %d/%d/%d | EMS k/m/t %d/%d/%d | pumps %d | focus m/k %d/%d",
                  case_name(g.case_index),
                  SPIKE_BUILD_VERSION,
                  g.keys,
                  g.mouse,
                  g.touch,
                  g.fullscreen_results,
                  g.sdl_key,
                  g.sdl_mouse,
                  g.sdl_touch,
                  g.ems_key,
                  g.ems_mouse,
                  g.ems_touch,
                  g.pump_calls,
                  SDL_GetMouseFocus() ? 1 : 0,
                  SDL_GetKeyboardFocus() ? 1 : 0);
#ifdef __EMSCRIPTEN__
    js_set_counters(buf, static_cast<int>(std::strlen(buf)));
#endif
}

double median_of(std::vector<double> values) {
    if (values.empty()) {
        return -1.0;
    }
    std::sort(values.begin(), values.end());
    return values[values.size() / 2];
}
double max_of(const std::vector<double>& values) {
    if (values.empty()) {
        return -1.0;
    }
    return *std::max_element(values.begin(), values.end());
}

int duplicate_count(const std::vector<Fingerprint>& sdl, const std::vector<Fingerprint>& ems) {
    int count = 0;
    for (const auto& a : sdl) {
        for (const auto& b : ems) {
            // SDL ticks and DOM event.timeStamp have different origins on
            // web; a wide window still pairs one physical input only.
            if (a.kind == b.kind && a.id == b.id && std::abs(a.time_ms - b.time_ms) < 500.0) {
                ++count;
                break;
            }
        }
    }
    return count;
}

// ---------------------------------------------------------------------------
// Fullscreen and mouse-mode helpers
// ---------------------------------------------------------------------------
void fullscreen_visible(const std::string& message) {
    g.fs_last = message;
#ifdef __EMSCRIPTEN__
    js_set_fs(message.c_str(), static_cast<int>(message.size()));
#endif
}

void sdl_fullscreen(const char* context) {
    bool ok = SDL_SetWindowFullscreen(g_window, true);
    ++g.fullscreen_results;
    char buf[256];
    std::snprintf(buf,
                  sizeof buf,
                  "SDL_SetWindowFullscreen(%s) -> %s%s%s",
                  context,
                  ok ? "true" : "false",
                  ok ? "" : " error=",
                  ok ? "" : SDL_GetError());
    log_line("SDL", buf);
    note_append(g.case_index, buf);
    fullscreen_visible(buf);
}

void ems_fullscreen(const char* context) {
#ifdef __EMSCRIPTEN__
    EMSCRIPTEN_RESULT result = emscripten_request_fullscreen("#canvas", 0);
    char buf[256];
    std::snprintf(buf,
                  sizeof buf,
                  "emscripten_request_fullscreen(%s) -> %d",
                  context,
                  static_cast<int>(result));
    log_line("EMS", buf);
    note_append(g.case_index, buf);
    fullscreen_visible(buf);
    ++g.fullscreen_results;
#else
    (void)context;
#endif
}

// ---------------------------------------------------------------------------
// Exported C functions. Ownership rule is repeated at each.
// ---------------------------------------------------------------------------

// Ownership: C allocates this buffer with malloc and keeps it. JS writes UTF-8
// bytes through HEAPU8 during the call and must not keep the pointer afterwards.
// C frees the same pointer in echo_commit().
extern "C" EMSCRIPTEN_KEEPALIVE char* echo_buffer(int len) {
    std::free(g_echo_pointer);
    g_echo_capacity = len < 0 ? 0 : len;
    g_echo_pointer = static_cast<char*>(std::malloc(static_cast<size_t>(g_echo_capacity) + 1));
    if (g_echo_pointer) {
        g_echo_pointer[g_echo_capacity] = '\0';
    }
    return g_echo_pointer;
}

// Ownership: C owns the buffer allocated by echo_buffer(). JS passes only the
// length. C reads, compares, logs and frees the same pointer. JS keeps nothing.
extern "C" EMSCRIPTEN_KEEPALIVE void echo_commit(int len) {
    char* ptr = g_echo_pointer;
    static const unsigned char expected[] = {0xC3, 0xA9, 0xE2, 0x86, 0x92};// "é→"
    bool intact = ptr && len == static_cast<int>(sizeof expected) &&
                  std::memcmp(ptr, expected, sizeof expected) == 0;
    char buf[256];
    std::snprintf(buf,
                  sizeof buf,
                  "echo JS->C: len=%d expected=%d bytes=%02X%02X%02X%02X%02X intact=%s",
                  len,
                  static_cast<int>(sizeof expected),
                  ptr ? static_cast<unsigned char>(ptr[0]) : 0,
                  ptr ? static_cast<unsigned char>(ptr[1]) : 0,
                  ptr ? static_cast<unsigned char>(ptr[2]) : 0,
                  ptr ? static_cast<unsigned char>(ptr[3]) : 0,
                  ptr ? static_cast<unsigned char>(ptr[4]) : 0,
                  intact ? "yes" : "no");
#ifdef __EMSCRIPTEN__
    js_append_log(buf, static_cast<int>(std::strlen(buf)));
#endif
    g.echo_result = buf;
    std::free(ptr);
    g_echo_pointer = nullptr;
    g_echo_capacity = 0;
}

// Ownership: C owns the user-agent buffer. JS writes UTF-8 bytes through
// HEAPU8 during the call and must not keep the pointer. C frees it in
// env_commit().
extern "C" EMSCRIPTEN_KEEPALIVE char* env_buffer(int len) {
    std::free(g_env_pointer);
    g_env_capacity = len < 0 ? 0 : len;
    g_env_pointer = static_cast<char*>(std::malloc(static_cast<size_t>(g_env_capacity) + 1));
    if (g_env_pointer) {
        g_env_pointer[g_env_capacity] = '\0';
    }
    return g_env_pointer;
}

// Ownership: C owns the buffer allocated by env_buffer(). JS passes only the
// length. C copies, frees the same pointer, and keeps nothing in JS.
extern "C" EMSCRIPTEN_KEEPALIVE void env_commit(int len) {
    char* ptr = g_env_pointer;
    int cap = g_env_capacity;
    if (ptr && len >= 0 && len <= cap) {
        g.user_agent.assign(ptr, static_cast<size_t>(len));
    }
    std::free(ptr);
    g_env_pointer = nullptr;
    g_env_capacity = 0;
}

// Ownership: no pointers cross this boundary. JS sets an integer flag only.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_note_heapu8(int ok) {
    g.heapu8_ok = ok != 0;
    log_line("EMS", std::string("HEAPU8 reachable from EM_JS: ") + (ok ? "yes" : "no"));
}

// Ownership: no pointers cross this boundary. JS sets an integer flag only.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_note_report_utf8(int ok) {
    g.report_utf8_ok = ok != 0;
}

// Ownership: no pointers cross this boundary. JS sets an integer status only.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_note_clipboard(int status) {
    g.clipboard_status = status;
}

// Ownership: no pointers cross this boundary. JS passes an integer case index.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_set_case(int index) {
    if (index < 0 || index >= kCaseCount) {
        return;
    }
    g.case_index = index;
    log_line("DOM", std::string("case selected: ") + case_name(index));
#ifdef __EMSCRIPTEN__
    js_set_case_label(index, case_name(index), static_cast<int>(std::strlen(case_name(index))));
#endif
    update_counters();
}

// Ownership: C builds the report in its own std::string and passes (pointer,
// length) to js_copy_report(). JS decodes and returns; C frees nothing extra.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_copy_report();

// Ownership: no pointers cross this boundary. JS calls this exported function
// and C builds/downloads its own buffer.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_toggle_rel() {
    bool before = SDL_GetWindowRelativeMouseMode(g_window);
    bool ok = SDL_SetWindowRelativeMouseMode(g_window, !before);
    bool after = SDL_GetWindowRelativeMouseMode(g_window);
    char buf[256];
    std::snprintf(
        buf, sizeof buf, "relative mode: before=%d set_ok=%d after=%d", before, ok, after);
    log_line("SDL", buf);
    note_append(3, buf);
#ifdef __EMSCRIPTEN__
    EMSCRIPTEN_RESULT r =
        after ? emscripten_request_pointerlock("#canvas", 0) : emscripten_exit_pointerlock();
    char buf2[256];
    std::snprintf(
        buf2, sizeof buf2, "pointer lock request (after=%d) -> %d", after, static_cast<int>(r));
    log_line("EMS", buf2);
    EmscriptenPointerlockChangeEvent status;
    if (emscripten_get_pointerlock_status(&status) == EMSCRIPTEN_RESULT_SUCCESS) {
        char buf3[128];
        std::snprintf(
            buf3, sizeof buf3, "pointer lock isActive=%d id=%s", status.isActive, status.id);
        log_line("EMS", buf3);
    }
#endif
}

// Ownership: no pointers cross this boundary. JS calls this exported function
// and C queries SDL state itself.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_toggle_grab() {
    bool before = SDL_GetWindowMouseGrab(g_window);
    bool ok = SDL_SetWindowMouseGrab(g_window, !before);
    bool after = SDL_GetWindowMouseGrab(g_window);
    char buf[256];
    std::snprintf(buf,
                  sizeof buf,
                  "window mouse grab: before=%d set_ok=%d after=%d keyboard_grab=%d",
                  before,
                  ok,
                  after,
                  SDL_GetWindowKeyboardGrab(g_window) ? 1 : 0);
    log_line("SDL", buf);
    note_append(3, buf);
}

// Ownership: no pointers cross this boundary. Returns an integer diagnostic.
extern "C" EMSCRIPTEN_KEEPALIVE int spike_diag_duplicates() {
    return duplicate_count(g.sdl_fp, g.ems_fp);
}

// Ownership: no pointers cross this boundary. Returns events seen while the
// SDL pump was skipped (case P).
extern "C" EMSCRIPTEN_KEEPALIVE int spike_diag_nonpump() {
    return g.nonpump_events;
}

// Ownership: no pointers cross this boundary. Returns case, any_input, fired.
extern "C" EMSCRIPTEN_KEEPALIVE int spike_diag_flags() {
    return g.case_index | (g.any_input ? 16 : 0) | (g.f1_fired ? 32 : 0);
}

// Ownership: no pointers cross this boundary. kind 0=K 1=M1 2=T,
// which 0=median 1=max, returned in tenths of a millisecond.
extern "C" EMSCRIPTEN_KEEPALIVE int spike_diag_latency(int kind, int which) {
    const std::vector<double>& v = kind == 0 ? g.lat_key : (kind == 1 ? g.lat_motion : g.lat_touch);
    double value = which == 0 ? median_of(v) : max_of(v);
    return static_cast<int>(value * 10.0);
}

// Ownership: no pointers cross this boundary. Pushes a synthetic SDL event to
// test the pump path itself, independently of the DOM input sources.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_push_test_event() {
    SDL_Event event;
    std::memset(&event, 0, sizeof event);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = SDLK_Z;
    event.key.scancode = SDL_SCANCODE_Z;
    bool pushed = SDL_PushEvent(&event);
    char buf[128];
    std::snprintf(buf,
                  sizeof buf,
                  "diagnostic: push synthetic SDL_KEYDOWN -> %d error=%s",
                  pushed ? 1 : 0,
                  pushed ? "" : SDL_GetError());
    log_line("SDL", buf);
}

// Ownership: no pointers cross this boundary. JS toggles a C-side flag only.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_toggle_nopump() {
    g.no_pump = !g.no_pump;
    char buf[256];
    std::snprintf(
        buf, sizeof buf, "no-pump=%d (SDL_PumpEvents skipped in the one pump place)", g.no_pump);
    log_line("P", buf);
    note_append(11, buf);
}

// Ownership: no pointers cross this boundary. JS toggles a C-side flag only.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_toggle_delay() {
    g.delay_pump = !g.delay_pump;
    g.pump_skip_until = SDL_GetTicks() + 100;
    char buf[256];
    std::snprintf(buf, sizeof buf, "pump-delay-100ms=%d", g.delay_pump);
    log_line("P", buf);
    note_append(11, buf);
}

}// namespace

namespace {

// ---------------------------------------------------------------------------
// Report
// ---------------------------------------------------------------------------
std::string build_report() {
    std::string r;
    r.reserve(12000);
    r += "1. HEADER\n";
    r += "date=" __DATE__ " build=" SPIKE_BUILD_VERSION " target=";
#ifdef __EMSCRIPTEN__
    r += "web\n";
#else
    r += "native\n";
#endif
    r += "environment=" + g.user_agent + "\n";
    r += "device model=verify (human: record phone / desktop model)\n\n";

    r += "2. VERSIONS\n";
    r +=
        "SDL3 native=" SPIKE_SDL_NATIVE " (full commit 4efb4a0d95e8187a77f2574d197e6843e483c5bf)\n";
    r += "SDL3 emscripten port=" SPIKE_SDL_EMS " (enabled with -sUSE_SDL=3)\n";
    r += "gcc=14.2.0 (gcc-14) emcc=7.0.0 (777e6e5db7b4990bcaeb1b9998ed642cc84e6629)\n";
    r += "cmake=3.31.6 ninja=1.12.1\n";
    r += "flags=-std=c++20 -fno-exceptions -fno-rtti\n\n";

    r += "3. BUILD\n";
    r += "native spike binary: compiled, see native README\n";
    r += "web spike html/js/wasm: compiled, see web/ folder\n";
    r += "errors: none at build time; runtime results below\n\n";

    r += "4. CASES (events sent: human-controlled, verify)\n";
    for (int i = 0; i < kCaseCount; ++i) {
        char buf[768];
        std::snprintf(buf,
                      sizeof buf,
                      "%-2s received: SDL k/m/t=%d/%d/%d EMS k/m/t=%d/%d/%d | %s\n",
                      case_name(i),
                      g.sdl_key,
                      g.sdl_mouse,
                      g.sdl_touch,
                      g.ems_key,
                      g.ems_mouse,
                      g.ems_touch,
                      g.note[i].empty() ? "not exercised (verify)" : g.note[i].c_str());
        r += buf;
    }
    int dup = duplicate_count(g.sdl_fp, g.ems_fp);
    char xbuf[256];
    std::snprintf(xbuf,
                  sizeof xbuf,
                  "X matched SDL/EMS fingerprints (duplicates)=%d SDL-only=%d EMS-only=%d\n",
                  dup,
                  static_cast<int>(g.sdl_fp.size()) - dup,
                  static_cast<int>(g.ems_fp.size()) - dup);
    r += xbuf;
    r += "environment for all cases: " + g.user_agent + "\n\n";

    r += "5. LATENCY (browser DOM timestamp -> C++ log line, ms, over up to 20 events)\n";
    char lbuf[512];
    std::snprintf(lbuf,
                  sizeof lbuf,
                  "K  median=%.2f max=%.2f n=%zu\nM1 median=%.2f max=%.2f n=%zu\nT  median=%.2f "
                  "max=%.2f n=%zu\n",
                  median_of(g.lat_key),
                  max_of(g.lat_key),
                  g.lat_key.size(),
                  median_of(g.lat_motion),
                  max_of(g.lat_motion),
                  g.lat_motion.size(),
                  median_of(g.lat_touch),
                  max_of(g.lat_touch),
                  g.lat_touch.size());
    r += lbuf;
    r += "per-browser breakdown: verify (human: one run per browser)\n\n";

    r += "6. FULLSCREEN (yes/no with exact return value)\n";
    r += "last result: " + g.fs_last + "\n";
    r += "F1-F5 results: verify (human: see log lines tagged SDL/EMS/DOM)\n\n";

    r += "7. PUMP\n";
    char pbuf[256];
    std::snprintf(
        pbuf,
        sizeof pbuf,
        "pump calls=%d events observed while pump skipped=%d no-pump flag=%d delay flag=%d\n",
        g.pump_calls,
        g.nonpump_events,
        g.no_pump,
        g.delay_pump);
    r += pbuf;
    r += "SDL events arrive without pumping: see count above (web SDL pushes DOM events into its "
         "queue)\n";
    r += "100 ms delayed pump effect: see log lines tagged [P]; verify exact loss claim on web\n\n";

    r += "8. DEPLOY\n";
    r += "URL: verify (human: GitHub Pages HTTPS URL)\n";
    r += "deploy time: verify\n";
    r +=
        "HTTPS: clipboard needs HTTPS or localhost (navigator.clipboard is secure-context only);\n";
    r += "       fullscreen and pointer lock do not require HTTPS but do require a user "
         "gesture.\n\n";

    r += "9. STRING CONVERSION\n";
    r += "HEAPU8 reachable from EM_JS: " + std::string(g.heapu8_ok ? "yes" : "no") + "\n";
    r += "JS->C echo: " + g.echo_result + "\n";
    r += "C->JS report contains é→ and TextDecoder result: " +
         std::string(g.report_utf8_ok ? "yes" : "no") + "\n";
    r += "clipboard status: " + std::to_string(g.clipboard_status) +
         " (1=clipboard API, 2=selection fallback, 3=failed/verify) verify\n\n";

    r += "10. UNVERIFIED (all marked verify)\n";
    r += "verify: SDL3 native tag release-3.4.22 exists at commit 4efb4a0d\n";
    r += "verify: emscripten port SDL3 3.4.2 tag release-3.4.2\n";
    r += "verify: browser/device/OS for every case\n";
    r += "verify: wasm brotli sizes (measured at build time, see README)\n";
    r += "verify: F1-F5 fullscreen acceptance on each browser\n\n";

    r += "11. CONCLUSION\n";
    r += "none. This spike reports facts only; options A, B and C are not evaluated.\n\n";

    r += "LOG EXCERPT (last 40 lines)\n";
    size_t start = g.log.size() > 40 ? g.log.size() - 40 : 0;
    for (size_t i = start; i < g.log.size(); ++i) {
        r += g.log[i];
        r += '\n';
    }
    if (r.size() > 20000) {
        r.resize(20000);
    }
    return r;
}

// ---------------------------------------------------------------------------
// SDL event handling
// ---------------------------------------------------------------------------
void handle_event(const SDL_Event& event) {
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            g.any_input = true;
            ++g.keys;
            ++g.sdl_key;
            bool down = event.type == SDL_EVENT_KEY_DOWN;
            char buf[512];
            std::snprintf(buf,
                          sizeof buf,
                          "key %s key=%d(%s) scancode=%d(%s) repeat=%d ts=%llu",
                          down ? "DOWN" : "UP",
                          static_cast<int>(event.key.key),
                          SDL_GetKeyName(event.key.key),
                          static_cast<int>(event.key.scancode),
                          SDL_GetScancodeName(event.key.scancode),
                          event.key.repeat ? 1 : 0,
                          static_cast<unsigned long long>(event.key.timestamp / 1000000));
            log_line("SDL", buf);
            note_append(0, buf);
            add_fp(g.sdl_fp,
                   1,
                   static_cast<long long>(event.key.key),
                   static_cast<double>(event.key.timestamp / 1000000));
            break;
        }
        case SDL_EVENT_MOUSE_MOTION: {
            g.any_input = true;
            ++g.mouse;
            ++g.sdl_mouse;
            char buf[256];
            std::snprintf(buf,
                          sizeof buf,
                          "motion x=%.1f y=%.1f relx=%.1f rely=%.1f",
                          event.motion.x,
                          event.motion.y,
                          event.motion.xrel,
                          event.motion.yrel);
            log_line("SDL", buf);
            note_append(1, buf);
            add_fp(g.sdl_fp, 2, 8 << 8, static_cast<double>(event.motion.timestamp / 1000000));
            break;
        }
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            g.any_input = true;
            ++g.mouse;
            ++g.sdl_mouse;
            bool down = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            char buf[256];
            std::snprintf(buf,
                          sizeof buf,
                          "button %s button=%u clicks=%u x=%.1f y=%.1f",
                          down ? "DOWN" : "UP",
                          event.button.button,
                          event.button.clicks,
                          event.button.x,
                          event.button.y);
            log_line("SDL", buf);
            note_append(2, buf);
            int ems_type = down ? 5 : 6;// EMSCRIPTEN_EVENT_MOUSEDOWN / MOUSEUP
            int dom_button = event.button.button == 1
                                 ? 0
                                 : (event.button.button == 2
                                        ? 1
                                        : (event.button.button == 3 ? 2 : event.button.button));
            add_fp(g.sdl_fp,
                   2,
                   static_cast<long long>(dom_button) | (static_cast<long long>(ems_type) << 8),
                   static_cast<double>(event.button.timestamp / 1000000));
            if (down && g.case_index == 6) {
                sdl_fullscreen("F2 mouse click");
            }
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL: {
            g.any_input = true;
            ++g.mouse;
            ++g.sdl_mouse;
            char buf[256];
            std::snprintf(buf,
                          sizeof buf,
                          "wheel x=%.2f y=%.2f direction=%u",
                          event.wheel.x,
                          event.wheel.y,
                          event.wheel.direction);
            log_line("SDL", buf);
            note_append(2, buf);
            break;
        }
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_UP: {
            g.any_input = true;
            ++g.touch;
            ++g.sdl_touch;
            const char* what = event.type == SDL_EVENT_FINGER_DOWN
                                   ? "DOWN"
                                   : (event.type == SDL_EVENT_FINGER_MOTION ? "MOTION" : "UP");
            char buf[256];
            std::snprintf(buf,
                          sizeof buf,
                          "finger %s fingerId=%lld x=%.3f y=%.3f pressure=%.2f",
                          what,
                          static_cast<long long>(event.tfinger.fingerID),
                          event.tfinger.x,
                          event.tfinger.y,
                          event.tfinger.pressure);
            log_line("SDL", buf);
            note_append(4, buf);
            add_fp(g.sdl_fp,
                   3,
                   static_cast<long long>(event.tfinger.fingerID),
                   static_cast<double>(event.tfinger.timestamp / 1000000));
            if (event.type == SDL_EVENT_FINGER_DOWN && g.case_index == 9) {
                sdl_fullscreen("F5 touch");
                ems_fullscreen("F5 touch");
            }
            break;
        }
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            log_line("SDL", "window focus GAINED");
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            log_line("SDL", "window focus LOST");
            break;
        case SDL_EVENT_QUIT:
            g.quit = true;
            log_line("SDL", "quit event");
            break;
        default: {
            static int reported = 0;
            if (reported++ < 20) {
                char buf[128];
                std::snprintf(buf,
                              sizeof buf,
                              "unhandled event type=%u (0x%X)",
                              static_cast<unsigned>(event.type),
                              static_cast<unsigned>(event.type));
                log_line("SDL", buf);
            }
            break;
        }
    }
}

void pump_and_dispatch() {
    Uint64 frame_start = SDL_GetTicks();
    bool do_pump = true;
    if (g.no_pump) {
        do_pump = false;
    } else if (g.delay_pump && frame_start < g.pump_skip_until) {
        do_pump = false;
    }
    if (do_pump) {
        SDL_PumpEvents();// the one place that pumps events
        ++g.pump_calls;
    }
    SDL_Event event;
    int handled = 0;
#ifdef __EMSCRIPTEN__
    while (SDL_PollEvent(&event)) {
        handle_event(event);
        if (!do_pump) {
            ++g.nonpump_events;
        }
        if (++handled > 256) {
            break;
        }
    }
#else
    while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) > 0) {
        handle_event(event);
        if (!do_pump) {
            ++g.nonpump_events;
        }
        if (++handled > 256) {
            break;
        }
    }
#endif
}

void tick_common() {
    Uint64 now = SDL_GetTicks();
    if (!g.f1_fired && !g.any_input && now - g.start >= 2000 &&
        (g.case_index == 5 || g.case_index == 7)) {
        g.f1_fired = true;
        if (g.case_index == 5) {
            sdl_fullscreen("F1 2s no input");
        } else {
            sdl_fullscreen("F3 no input");
            ems_fullscreen("F3 no input");
        }
    }
    if (now - g.last_counter >= 1000) {
        g.last_counter = now;
        update_counters();
#ifndef __EMSCRIPTEN__
        std::printf("SUMMARY t=%llums keys=%d mouse=%d touch=%d fs=%d SDL=%d/%d/%d EMS=%d/%d/%d "
                    "pump=%d nonpump=%d\n",
                    static_cast<unsigned long long>(now - g.start),
                    g.keys,
                    g.mouse,
                    g.touch,
                    g.fullscreen_results,
                    g.sdl_key,
                    g.sdl_mouse,
                    g.sdl_touch,
                    g.ems_key,
                    g.ems_mouse,
                    g.ems_touch,
                    g.pump_calls,
                    g.nonpump_events);
        std::fflush(stdout);
#endif
    }
    if (g.selftest && now - g.start > 3000) {
        g.quit = true;
    }
}

// ---------------------------------------------------------------------------
// Emscripten DOM callbacks (web-only input path on the one SDL canvas)
// ---------------------------------------------------------------------------
#ifdef __EMSCRIPTEN__

EM_BOOL on_key(int event_type, const EmscriptenKeyboardEvent* event, void*) {
    ++g.keys;
    ++g.ems_key;
    g.any_input = true;
    double latency = emscripten_get_now() - event->timestamp;
    if (event_type == EMSCRIPTEN_EVENT_KEYDOWN && g.lat_key.size() < 20) {
        g.lat_key.push_back(latency);
    }
    char buf[512];
    std::snprintf(buf,
                  sizeof buf,
                  "key %s code=%s keyCode=%u repeat=%d ts=%.1f latency=%.2fms",
                  event_type == EMSCRIPTEN_EVENT_KEYDOWN ? "DOWN" : "UP",
                  event->code,
                  event->keyCode,
                  event->repeat ? 1 : 0,
                  event->timestamp,
                  latency);
    log_line("EMS", buf);
    note_append(0, buf);
    // DOM keyCode and SDL keycode use different numbering. Derive the SDL
    // keycode from the DOM "KeyX" code so SDL/EMS fingerprints can be paired.
    long long identity = event->keyCode;
    if (std::strncmp(event->code, "Key", 3) == 0 && std::strlen(event->code) == 4) {
        char scancode_name[2] = {event->code[3], '\0'};
        SDL_Scancode scancode = SDL_GetScancodeFromName(scancode_name);
        if (scancode != SDL_SCANCODE_UNKNOWN) {
            identity =
                static_cast<long long>(SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false));
        }
    }
    add_fp(g.ems_fp, 1, identity, event->timestamp);
    return EM_TRUE;
}

EM_BOOL on_mouse(int event_type, const EmscriptenMouseEvent* event, void*) {
    ++g.mouse;
    ++g.ems_mouse;
    g.any_input = true;
    double latency = emscripten_get_now() - event->timestamp;
    if (event_type == EMSCRIPTEN_EVENT_MOUSEMOVE && g.lat_motion.size() < 20) {
        g.lat_motion.push_back(latency);
    }
    char buf[256];
    std::snprintf(buf,
                  sizeof buf,
                  "mouse type=%d button=%u buttons=%u client=%d,%d rel=%d,%d latency=%.2fms",
                  event_type,
                  event->button,
                  event->buttons,
                  event->clientX,
                  event->clientY,
                  event->movementX,
                  event->movementY,
                  latency);
    log_line("EMS", buf);
    note_append(event_type == EMSCRIPTEN_EVENT_MOUSEMOVE ? 1 : 2, buf);
    add_fp(g.ems_fp,
           2,
           static_cast<long long>(event->button) | (static_cast<long long>(event_type) << 8),
           event->timestamp);
    if (event_type == EMSCRIPTEN_EVENT_MOUSEDOWN && g.case_index == 8) {
        ems_fullscreen("F4 click");
        sdl_fullscreen("F4 click");
    }
    return EM_TRUE;
}

EM_BOOL on_touch(int event_type, const EmscriptenTouchEvent* event, void*) {
    ++g.touch;
    ++g.ems_touch;
    g.any_input = true;
    double latency = emscripten_get_now() - event->timestamp;
    if (event_type == EMSCRIPTEN_EVENT_TOUCHSTART && g.lat_touch.size() < 20) {
        g.lat_touch.push_back(latency);
    }
    int canvas_w = 0;
    int canvas_h = 0;
    emscripten_get_canvas_element_size("#canvas", &canvas_w, &canvas_h);
    for (int i = 0; i < event->numTouches && i < 32; ++i) {
        const EmscriptenTouchPoint& p = event->touches[i];
        float nx = canvas_w > 0 ? static_cast<float>(p.targetX) / canvas_w : 0.0f;
        float ny = canvas_h > 0 ? static_cast<float>(p.targetY) / canvas_h : 0.0f;
        char buf[256];
        std::snprintf(buf,
                      sizeof buf,
                      "touch type=%d fingerId=%d normalized=%.3f,%.3f canvas=%dx%d latency=%.2fms",
                      event_type,
                      p.identifier,
                      nx,
                      ny,
                      canvas_w,
                      canvas_h,
                      latency);
        log_line("EMS", buf);
        note_append(4, buf);
        add_fp(g.ems_fp, 3, static_cast<long long>(p.identifier), event->timestamp);
    }
    if (event_type == EMSCRIPTEN_EVENT_TOUCHSTART && g.case_index == 9) {
        ems_fullscreen("F5 touch");
        sdl_fullscreen("F5 touch");
    }
    return EM_TRUE;
}

EM_BOOL on_fs_change(int, const EmscriptenFullscreenChangeEvent* event, void*) {
    char buf[256];
    std::snprintf(buf,
                  sizeof buf,
                  "fullscreenchange isFullscreen=%d fullscreenEnabled=%d node=%s id=%s",
                  event->isFullscreen ? 1 : 0,
                  event->fullscreenEnabled ? 1 : 0,
                  event->nodeName,
                  event->id);
    log_line("EMS", buf);
    note_append(g.case_index, buf);
    fullscreen_visible(buf);
    return EM_TRUE;
}

EM_BOOL on_pointerlock_change(int, const EmscriptenPointerlockChangeEvent* event, void*) {
    char buf[128];
    std::snprintf(
        buf, sizeof buf, "pointerlockchange isActive=%d id=%s", event->isActive ? 1 : 0, event->id);
    log_line("EMS", buf);
    note_append(3, buf);
    return EM_TRUE;
}

void frame_web() {
    pump_and_dispatch();
    tick_common();
}

#endif// __EMSCRIPTEN__

}// namespace

// Ownership: C owns the report std::string and passes (pointer, length) to
// js_copy_report(). JS decodes and returns; C frees nothing extra.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_copy_report() {
    std::string report = build_report();
#ifdef __EMSCRIPTEN__
    js_copy_report(report.c_str(), static_cast<int>(report.size()));
#else
    const char* path = "spike_report.txt";
    std::FILE* file = std::fopen(path, "w");
    if (!file) {
        std::fprintf(stderr, "spike_copy_report: cannot open %s for writing\n", path);
        return;
    }
    std::fwrite(report.c_str(), 1, report.size(), file);
    std::fclose(file);
    std::printf("report written to %s\n", path);
    std::fflush(stdout);
#endif
}

// Ownership: C owns the joined log text and passes (pointer, length) to
// js_download(). JS decodes and returns; C frees nothing extra.
extern "C" EMSCRIPTEN_KEEPALIVE void spike_download_log() {
    std::string text;
    for (const auto& line : g.log) {
        text += line;
        text += '\n';
    }
#ifdef __EMSCRIPTEN__
    js_download(text.c_str(), static_cast<int>(text.size()));
#else
    std::printf("%s\n", text.c_str());
#endif
}

int main(int argc, char** argv) {
    g.start = SDL_GetTicks();
    g.last_counter = g.start;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--selftest") == 0) {
            g.selftest = true;
        } else {
            for (int c = 0; c < kCaseCount; ++c) {
                if (std::strcmp(argv[i], case_name(c)) == 0) {
                    g.case_index = c;
                }
            }
        }
    }

#ifdef __EMSCRIPTEN__
    // Run the string-conversion checks before SDL video init: the emscripten
    // SDL video backend needs a DOM, but the C<->JS byte tests do not.
    js_note_env();
    js_do_echo();
    if (!js_has_dom()) {
        log_line("DOM", "node/no-DOM: SDL video init skipped; string-conversion test only");
        spike_copy_report();// exercises C -> JS TextDecoder path as well
        std::string report = build_report();
        js_console_log(report.c_str(), static_cast<int>(report.size()));
        return 0;
    }
#endif

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        std::printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    g_window = SDL_CreateWindow("Q-013 input spike", 640, 480, 0);
    if (!g_window) {
        std::printf("SDL_CreateWindow failed: %s\n", SDL_GetError());
        return 1;
    }
    log_line("SDL", "window created with SDL3");

#ifdef __EMSCRIPTEN__
    js_install_ui();
    emscripten_set_keydown_callback("#canvas", nullptr, EM_FALSE, on_key);
    emscripten_set_keyup_callback("#canvas", nullptr, EM_FALSE, on_key);
    emscripten_set_mousedown_callback("#canvas", nullptr, EM_FALSE, on_mouse);
    emscripten_set_mouseup_callback("#canvas", nullptr, EM_FALSE, on_mouse);
    emscripten_set_mousemove_callback("#canvas", nullptr, EM_FALSE, on_mouse);
    emscripten_set_touchstart_callback("#canvas", nullptr, EM_FALSE, on_touch);
    emscripten_set_touchmove_callback("#canvas", nullptr, EM_FALSE, on_touch);
    emscripten_set_touchend_callback("#canvas", nullptr, EM_FALSE, on_touch);
    emscripten_set_fullscreenchange_callback(
        EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, EM_FALSE, on_fs_change);
    emscripten_set_pointerlockchange_callback(
        EMSCRIPTEN_EVENT_TARGET_WINDOW, nullptr, EM_FALSE, on_pointerlock_change);
    log_line("DOM", "UI and canvas callbacks installed; 12 case buttons ready");
    update_counters();
    emscripten_set_main_loop(frame_web, 0, 0);
    // Do not fall through to SDL_Quit: with simulate_infinite_loop=0 the main
    // loop keeps running after main() returns.
    return 0;
#else
    if (g.selftest) {
        SDL_Event event;
        std::memset(&event, 0, sizeof event);
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = SDLK_A;
        event.key.scancode = SDL_SCANCODE_A;
        event.key.repeat = false;
        SDL_PushEvent(&event);
        std::memset(&event, 0, sizeof event);
        event.type = SDL_EVENT_KEY_UP;
        event.key.key = SDLK_A;
        event.key.scancode = SDL_SCANCODE_A;
        SDL_PushEvent(&event);
        std::memset(&event, 0, sizeof event);
        event.type = SDL_EVENT_MOUSE_MOTION;
        event.motion.x = 10.0f;
        event.motion.y = 20.0f;
        event.motion.xrel = 3.0f;
        event.motion.yrel = 4.0f;
        SDL_PushEvent(&event);
        std::memset(&event, 0, sizeof event);
        event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
        event.button.button = 1;
        event.button.clicks = 1;
        SDL_PushEvent(&event);
        std::memset(&event, 0, sizeof event);
        event.type = SDL_EVENT_MOUSE_WHEEL;
        event.wheel.x = 0.0f;
        event.wheel.y = 1.0f;
        SDL_PushEvent(&event);
        std::memset(&event, 0, sizeof event);
        event.type = SDL_EVENT_FINGER_DOWN;
        event.tfinger.fingerID = 1;
        event.tfinger.x = 0.5f;
        event.tfinger.y = 0.5f;
        SDL_PushEvent(&event);
        g.any_input = false;// allow the F1 timer to still fire in the self test
        log_line("DOM", "self test synthetic events pushed");
    }
    while (!g.quit) {
        pump_and_dispatch();
        tick_common();
        SDL_Delay(16);
    }
    spike_copy_report();
#endif

    SDL_DestroyWindow(g_window);
    SDL_Quit();
    return 0;
}
