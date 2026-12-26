// Spoken Players voices (sahnetee's voicepack, installed by the player) for Companion Voice. The voicepack registers
// one SAPI voice per model (SpokenPlayers_<race>_<sex>); a line starting with {sp:N} is said by the model's speaker N,
// and SAPI's pitch shifts it by semitones. We speak through SAPI on a worker thread of our own and stream its audio
// into the same slots as the helper's lines, so Stop, IsSpeaking and the volume work alike.
//
//   CompanionVoiceEngine.SpeakSP(model, speaker, text[, volume[, speed[, pitch]]]) -> id | nil, err
//   CompanionVoiceEngine.SpokenVoices() -> { [model] = true, ... }      the voicepack's installed models
//
// Included by cv_module.h before CompanionVoice_OpenLib.

#include <ole2.h>
#include <sapi.h>
#include <math.h>

static const GUID SP_CLSID_SpVoice = {0x96749377, 0x3391, 0x11d2, {0x9e, 0xe3, 0x00, 0xc0, 0x4f, 0x79, 0x73, 0x96}};
static const GUID SP_CLSID_SpStream = {0x715d9c59, 0x4442, 0x11d2, {0x96, 0x05, 0x00, 0xc0, 0x4f, 0x8e, 0xe6, 0x28}};
static const GUID SP_CLSID_SpObjectToken = {0xef411752, 0x3736, 0x4cb4, {0x9c, 0x8c, 0x8e, 0xf4, 0xcc, 0xb5, 0x8e, 0xfe}};
static const GUID SP_FMT_WaveFormatEx = {0xc31adbae, 0x527f, 0x4ff5, {0xa2, 0x30, 0xf6, 0x2b, 0xb6, 0x1f, 0xf7, 0x0c}};

#define SP_RATE 22050                                                     // every Spoken Players model
#define SP_TOKENS L"SOFTWARE\\Microsoft\\Speech\\Voices\\Tokens"
#define SP_TEXT 2400

static void lua_pushboolean(lua_State *L, int b) { g_lua->pushboolean(L, b); }

static struct {
    bool busy;                                                            // a request is waiting
    unsigned id;
    char model[64];
    int speaker, pitch, rate;
    wchar_t text[SP_TEXT];
} g_spReq;
static CRITICAL_SECTION g_spLock;
static HANDLE g_spWake = NULL;
static bool g_spInit = false;

// ---------------------------------------------------------------- the SAPI output: an IStream that feeds a slot
// SAPI writes 22.05 kHz; the slots play 24 kHz, so each chunk is resampled on the way (linear, with carry-over).
struct SpSink final : public IStream {
    LONG refs; unsigned id; double t; short prev; ULONGLONG pos; bool stopped;
    SpSink(unsigned i) : refs(1), id(i), t(0), prev(0), pos(0), stopped(false) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID r, void **o) override
    {
        if (r == IID_IUnknown || r == IID_IStream || r == IID_ISequentialStream) { *o = this; AddRef(); return S_OK; }
        *o = NULL; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs); }
    ULONG STDMETHODCALLTYPE Release() override { LONG r = InterlockedDecrement(&refs); if (!r) delete this; return r; }
    HRESULT STDMETHODCALLTYPE Read(void *, ULONG, ULONG *n) override { if (n) *n = 0; return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Write(const void *pv, ULONG cb, ULONG *written) override
    {
        const short *in = (const short *)pv;
        ULONG n = cb / 2;
        if (written) *written = cb;
        pos += cb;
        static short out[16384];
        const double step = (double)SP_RATE / CV_RATE;
        EnterCriticalSection(&g_cvLock);
        CvStream *s = CvFind(id);
        if (!s || s->ended) { stopped = true; LeaveCriticalSection(&g_cvLock); return STG_E_CANTSAVE; }   // stopped: SAPI aborts the line
        ULONG k = 0;
        while (n && t <= (double)(n - 1)) {
            int i = (int)floor(t);
            double f = t - i;
            double a = i < 0 ? prev : in[i], b = in[i + 1 < (int)n ? i + 1 : n - 1];
            out[k++] = (short)(a + (b - a) * f);
            t += step;
            if (k == sizeof out / sizeof out[0]) { CvAppend(s, out, k); k = 0; }
        }
        if (k) CvAppend(s, out, k);
        if (n) { t -= n; prev = in[n - 1]; }
        LeaveCriticalSection(&g_cvLock);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER d, DWORD origin, ULARGE_INTEGER *np) override
    {
        if (origin != STREAM_SEEK_CUR || d.QuadPart != 0) { if (np) np->QuadPart = pos; return origin == STREAM_SEEK_END || d.QuadPart ? E_NOTIMPL : S_OK; }
        if (np) np->QuadPart = pos;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE CopyTo(IStream *, ULARGE_INTEGER, ULARGE_INTEGER *, ULARGE_INTEGER *) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Commit(DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE Revert() override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Stat(STATSTG *st, DWORD) override
    {
        memset(st, 0, sizeof *st); st->type = STGTY_STREAM; st->cbSize.QuadPart = pos; return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Clone(IStream **o) override { *o = NULL; return E_NOTIMPL; }
};

static void SpEnd(unsigned id)
{
    EnterCriticalSection(&g_cvLock);
    CvStream *s = CvFind(id);
    if (s) s->ended = 1;
    LeaveCriticalSection(&g_cvLock);
}

static void SpSay(ISpVoice *voice, unsigned id, const char *model, int speaker, int pitch, int rate, const wchar_t *text)
{
    wchar_t tokenId[160];
    _snwprintf(tokenId, 160, L"HKEY_LOCAL_MACHINE\\" SP_TOKENS L"\\SpokenPlayers_%hs", model);
    ISpObjectToken *token = NULL;
    ISpStream *stream = NULL;
    SpSink *sink = new SpSink(id);
    HRESULT hr = CoCreateInstance(SP_CLSID_SpObjectToken, NULL, CLSCTX_ALL, IID_ISpObjectToken, (void **)&token);
    if (SUCCEEDED(hr)) hr = token->SetId(NULL, tokenId, FALSE);
    if (SUCCEEDED(hr)) hr = voice->SetVoice(token);
    if (SUCCEEDED(hr)) hr = CoCreateInstance(SP_CLSID_SpStream, NULL, CLSCTX_ALL, IID_ISpStream, (void **)&stream);
    WAVEFORMATEX wf = {WAVE_FORMAT_PCM, 1, SP_RATE, SP_RATE * 2, 2, 16, 0};
    if (SUCCEEDED(hr)) hr = stream->SetBaseStream(sink, SP_FMT_WaveFormatEx, &wf);
    if (SUCCEEDED(hr)) hr = voice->SetOutput(stream, FALSE);
    if (SUCCEEDED(hr)) {
        voice->SetRate(rate);
        voice->SetVolume(100);
        static wchar_t xml[SP_TEXT * 2 + 96];
        int k = _snwprintf(xml, 96, L"<pitch middle=\"%d\">{sp:%d}", pitch, speaker);
        for (const wchar_t *c = text; *c && k < SP_TEXT * 2 + 60; c++) {
            if (*c == L'<') k += _snwprintf(xml + k, 8, L"&lt;");
            else if (*c == L'>') k += _snwprintf(xml + k, 8, L"&gt;");
            else if (*c == L'&') k += _snwprintf(xml + k, 8, L"&amp;");
            else xml[k++] = *c;
        }
        k += _snwprintf(xml + k, 16, L"</pitch>");
        xml[k] = 0;
        hr = voice->Speak(xml, SPF_IS_XML, NULL);
        voice->SetOutput(NULL, FALSE);
    }
    if (FAILED(hr) && !sink->stopped) logf("spoken players: %s speaker %d failed (%08lx)", model, speaker, (unsigned long)hr);
    if (stream) stream->Release();
    if (token) token->Release();
    sink->Release();
    SpEnd(id);
}

static DWORD WINAPI SpWorker(LPVOID)
{
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    ISpVoice *voice = NULL;
    HRESULT hr = CoCreateInstance(SP_CLSID_SpVoice, NULL, CLSCTX_ALL, IID_ISpVoice, (void **)&voice);
    if (FAILED(hr)) logf("spoken players: no SAPI voice object (%08lx)", (unsigned long)hr);
    static wchar_t text[SP_TEXT];
    for (;;) {
        WaitForSingleObject(g_spWake, INFINITE);
        for (;;) {
            EnterCriticalSection(&g_spLock);
            if (!g_spReq.busy) { LeaveCriticalSection(&g_spLock); break; }
            unsigned id = g_spReq.id;
            char model[64]; memcpy(model, g_spReq.model, sizeof model);
            int speaker = g_spReq.speaker, pitch = g_spReq.pitch, rate = g_spReq.rate;
            memcpy(text, g_spReq.text, sizeof text);
            g_spReq.busy = false;
            LeaveCriticalSection(&g_spLock);
            if (voice) SpSay(voice, id, model, speaker, pitch, rate, text);
            else SpEnd(id);
        }
    }
    return 0;
}

static bool SpEnsureWorker()
{
    if (g_spInit) return g_spWake != NULL;
    g_spInit = true;
    InitializeCriticalSection(&g_spLock);
    g_spWake = CreateEventW(NULL, FALSE, FALSE, NULL);
    HANDLE t = g_spWake ? CreateThread(NULL, 0, SpWorker, NULL, 0, NULL) : NULL;
    if (!t) { logf("spoken players: cannot start the speech thread"); return false; }
    CloseHandle(t);
    return true;
}

static bool SpInstalled(const char *model)
{
    wchar_t key[160];
    _snwprintf(key, 160, SP_TOKENS L"\\SpokenPlayers_%hs", model);
    HKEY h;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &h) != ERROR_SUCCESS) return false;
    RegCloseKey(h);
    return true;
}

// ---------------------------------------------------------------- Lua functions
static int __cdecl SP_Speak(lua_State *L)
{
    const char *model = luaL_checklstring(L, 1, NULL);
    int speaker = (int)luaL_checknumber(L, 2);
    size_t tn = 0;
    const char *text = luaL_checklstring(L, 3, &tn);
    if (!tn) { lua_pushnil(L); lua_pushstring(L, "no text"); return 2; }
    for (const char *c = model; *c; c++)
        if (!((*c >= 'a' && *c <= 'z') || *c == '_' || (*c >= '0' && *c <= '9')) || c - model > 60) { lua_pushnil(L); lua_pushstring(L, "bad model name"); return 2; }
    if (!SpInstalled(model)) { lua_pushnil(L); lua_pushstring(L, "Spoken Players voice not installed"); return 2; }
    if (!EnsureEngine()) { lua_pushnil(L); lua_pushstring(L, "audio engine failed to start"); return 2; }
    if (!SpEnsureWorker()) { lua_pushnil(L); lua_pushstring(L, "cannot start the speech thread"); return 2; }
    float vol = g_cvVolume;
    if (lua_gettop(L) >= 4 && lua_type(L, 4) == LUA_TNUMBER) vol *= (float)luaL_checknumber(L, 4);
    double speed = 1.0;
    if (lua_gettop(L) >= 5 && lua_type(L, 5) == LUA_TNUMBER) speed = luaL_checknumber(L, 5);
    int pitch = 0;
    if (lua_gettop(L) >= 6 && lua_type(L, 6) == LUA_TNUMBER) pitch = (int)luaL_checknumber(L, 6);
    pitch = pitch < -6 ? -6 : pitch > 6 ? 6 : pitch;
    int rate = (int)lround(10.0 * log(speed < 0.4 ? 0.4 : speed > 2.5 ? 2.5 : speed) / log(3.0));   // SAPI: 3^(rate/10)
    const char *err = NULL;
    int slot = CvOpenSlot(&err);
    if (slot < 0) { lua_pushnil(L); lua_pushstring(L, err); return 2; }
    unsigned id = g_cv[slot].s.id;
    ma_sound_set_volume(&g_cv[slot].snd, vol);
    EnterCriticalSection(&g_spLock);
    if (g_spReq.busy) SpEnd(g_spReq.id);                                  // a line still waiting is replaced
    g_spReq.busy = true;
    g_spReq.id = id;
    strncpy(g_spReq.model, model, sizeof g_spReq.model - 1);
    g_spReq.model[sizeof g_spReq.model - 1] = 0;
    g_spReq.speaker = speaker < 0 ? 0 : speaker;
    g_spReq.pitch = pitch;
    g_spReq.rate = rate < -10 ? -10 : rate > 10 ? 10 : rate;
    int wn = MultiByteToWideChar(CP_UTF8, 0, text, (int)(tn < 2000 ? tn : 2000), g_spReq.text, SP_TEXT - 1);
    g_spReq.text[wn > 0 ? wn : 0] = 0;
    LeaveCriticalSection(&g_spLock);
    SetEvent(g_spWake);
    ma_sound_start(&g_cv[slot].snd);                                      // silence until the first audio arrives
    g_cvCur = slot;
    lua_pushnumber(L, id);
    return 1;
}

static int __cdecl SP_Voices(lua_State *L)
{
    lua_createtable(L, 0, 64);
    HKEY h;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, SP_TOKENS, 0, KEY_READ, &h) != ERROR_SUCCESS) return 1;
    wchar_t name[256];
    for (DWORD i = 0;; i++) {
        DWORD n = 256;
        if (RegEnumKeyExW(h, i, name, &n, NULL, NULL, NULL, NULL) != ERROR_SUCCESS) break;
        if (wcsncmp(name, L"SpokenPlayers_", 14)) continue;
        char m[128];
        WideCharToMultiByte(CP_UTF8, 0, name + 14, -1, m, sizeof m, NULL, NULL);
        lua_pushboolean(L, 1);
        lua_setfield(L, -2, m);
    }
    RegCloseKey(h);
    return 1;
}
