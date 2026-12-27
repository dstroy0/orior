// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_audio.c: the device of Windows (audio_device.h). It plays through WASAPI. The thread of the device opens the
// output of the id of the device, or the default one, in shared mode. The output sets an event each time it has room.
// The output takes PCM of 16 bits in two channels at AUDIO_RATE, and the system converts it to the format of the
// output. At each event, the thread mixes the frames that fill the room and gives them to the output
//
// The handles of COM live on the stack of the thread, from its start to its end. A wait of the event ends after
// WINDOWS_AUDIO_WAIT_MS, and then the thread reads the word that stops it. An output that the system takes away ends
// the thread, and the game goes on with no sound
#if defined(_WIN32)
#define COBJMACROS
#include "audio_device.h"
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <windows.h>

#include "../../platform/windows/platform_windows.h"

// The length of the buffer of the output, 20 ms in units of 100 ns. Then the longest wait for the event of the
// output, after which the thread reads the word that stops it
#define WINDOWS_AUDIO_BUFFER_UNITS 200000
#define WINDOWS_AUDIO_WAIT_MS 100u

// The ids of COM of the enumerator of the outputs, its interface, the client of an output and its render service.
// The file names them here, so that the program needs no library of ids
static const CLSID s_enumerator_class = {
    0xbcde0395u, 0xe52fu, 0x467cu, {0x8eu, 0x3du, 0xc4u, 0x57u, 0x92u, 0x91u, 0x69u, 0x2eu}};
static const IID s_enumerator_id = {
    0xa95664d2u, 0x9614u, 0x4f35u, {0xa7u, 0x46u, 0xdeu, 0x8du, 0xb6u, 0x36u, 0x17u, 0xe6u}};
static const IID s_client_id = {
    0x1cb9ad4cu, 0xdbfau, 0x4c32u, {0xb1u, 0x78u, 0xc2u, 0xf5u, 0x68u, 0xa7u, 0x03u, 0xb2u}};
static const IID s_render_id = {
    0xf294acfcu, 0x3146u, 0x4483u, {0xa7u, 0xbfu, 0xadu, 0xdcu, 0xa7u, 0xc2u, 0x60u, 0xe2u}};
// the key of the name that the system shows for an output
static const PROPERTYKEY s_name_key = {
    {0xa45c254eu, 0xdf1cu, 0x4efdu, {0x80u, 0x20u, 0x67u, 0xd1u, 0x46u, 0xa8u, 0x50u, 0xe0u}}, 14u};

// The output of the thread: the enumerator, the endpoint, its client and its render service. Then the event that the
// output sets, and the frames of its buffer
typedef struct
{
    IMMDeviceEnumerator *enumerator;
    IMMDevice *endpoint;
    IAudioClient *client;
    IAudioRenderClient *render;
    HANDLE ready;
    UINT32 frames;
} WindowsAudio;

// The endpoint of the id `id` into `output`, or the default one for an empty id and for an id that the system has no
// more
static int windows_audio_found(WindowsAudio *output, const char *id)
{
    wchar_t wide[AUDIO_OUTPUT_BYTES];
    if ((id[0] != '\0') && platform_wide(id, wide, AUDIO_OUTPUT_BYTES) &&
        SUCCEEDED(IMMDeviceEnumerator_GetDevice(output->enumerator, wide, &output->endpoint)))
    {
        DWORD state = 0u;
        if (SUCCEEDED(IMMDevice_GetState(output->endpoint, &state)) && (state == DEVICE_STATE_ACTIVE))
        {
            return 1;
        }
        (void)IMMDevice_Release(output->endpoint);
        output->endpoint = EMBED_NULL;
    }
    return SUCCEEDED(
        IMMDeviceEnumerator_GetDefaultAudioEndpoint(output->enumerator, eRender, eConsole, &output->endpoint));
}

// The output of the id `id` opened into `output` and started. The answer is 1, or 0 where a call of the system refuses.
// A refusal leaves each handle that it took in `output`, for windows_audio_ended
static int windows_audio_begun(WindowsAudio *output, const char *id)
{
    const WAVEFORMATEX format = {.wFormatTag = WAVE_FORMAT_PCM,
                                 .nChannels = AUDIO_CHANNELS,
                                 .nSamplesPerSec = AUDIO_RATE,
                                 .nAvgBytesPerSec = AUDIO_RATE * AUDIO_CHANNELS * EMBED_SIZEOF(embed_i16),
                                 .nBlockAlign = AUDIO_CHANNELS * EMBED_SIZEOF(embed_i16),
                                 .wBitsPerSample = 16u,
                                 .cbSize = 0u};
    const DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM |
                        AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
    if (FAILED(CoCreateInstance(&s_enumerator_class, EMBED_NULL, CLSCTX_ALL, &s_enumerator_id,
                                (void **)&output->enumerator)) ||
        !windows_audio_found(output, id) ||
        FAILED(IMMDevice_Activate(output->endpoint, &s_client_id, CLSCTX_ALL, EMBED_NULL, (void **)&output->client)) ||
        FAILED(IAudioClient_Initialize(output->client, AUDCLNT_SHAREMODE_SHARED, flags, WINDOWS_AUDIO_BUFFER_UNITS, 0,
                                       &format, EMBED_NULL)))
    {
        return 0;
    }
    output->ready = CreateEventW(EMBED_NULL, FALSE, FALSE, EMBED_NULL);
    return (output->ready != EMBED_NULL) && SUCCEEDED(IAudioClient_SetEventHandle(output->client, output->ready)) &&
           SUCCEEDED(IAudioClient_GetBufferSize(output->client, &output->frames)) &&
           SUCCEEDED(IAudioClient_GetService(output->client, &s_render_id, (void **)&output->render)) &&
           SUCCEEDED(IAudioClient_Start(output->client));
}

// The room of the output `output` filled from the mixer of `device` at each event, until the word of `device` stops
// the thread or the output fails
static void windows_audio_played(AudioDevice *device, WindowsAudio *output)
{
    int going = 1;
    while (going && (EMBED_ATOMIC_LOAD(&device->stopped) == 0u))
    {
        if (WaitForSingleObject(output->ready, WINDOWS_AUDIO_WAIT_MS) != WAIT_OBJECT_0)
        {
            continue;
        }
        UINT32 padding = 0u;
        BYTE *out = EMBED_NULL;
        going = SUCCEEDED(IAudioClient_GetCurrentPadding(output->client, &padding));
        const UINT32 room = going ? (output->frames - padding) : 0u;
        going = going && SUCCEEDED(IAudioRenderClient_GetBuffer(output->render, room, &out));
        if (going)
        {
            // the buffer of the output holds `room` frames of two samples of 16 bits, as the format gives
            EMBED_CALL(audio.mixed, AudioCfg, .mixer = device->mixer, .out = (embed_i16 *)(void *)out, .count = room);
            going = SUCCEEDED(IAudioRenderClient_ReleaseBuffer(output->render, room, 0u));
            (void)EMBED_ATOMIC_ADD_32(&device->given, going ? room : 0u);
        }
    }
}

// each handle of `output` given back, the output stopped first
static void windows_audio_ended(WindowsAudio *output)
{
    if (output->client != EMBED_NULL)
    {
        (void)IAudioClient_Stop(output->client);
    }
    if (output->render != EMBED_NULL)
    {
        (void)IAudioRenderClient_Release(output->render);
    }
    if (output->client != EMBED_NULL)
    {
        (void)IAudioClient_Release(output->client);
    }
    if (output->endpoint != EMBED_NULL)
    {
        (void)IMMDevice_Release(output->endpoint);
    }
    if (output->enumerator != EMBED_NULL)
    {
        (void)IMMDeviceEnumerator_Release(output->enumerator);
    }
    if (output->ready != EMBED_NULL)
    {
        (void)CloseHandle(output->ready);
    }
}

// the thread of the device: COM entered, the output opened and fed, then each handle given back
static void windows_audio_run(void *context)
{
    AudioDevice *const device = (AudioDevice *)context;
    const HRESULT entered = CoInitializeEx(EMBED_NULL, COINIT_MULTITHREADED);
    WindowsAudio output = {0};
    if (windows_audio_begun(&output, device->id))
    {
        (void)EMBED_ATOMIC_EXCHANGE_32(&device->playing, 1u);
        windows_audio_played(device, &output);
        (void)EMBED_ATOMIC_EXCHANGE_32(&device->playing, 0u);
    }
    windows_audio_ended(&output);
    if (SUCCEEDED(entered))
    {
        CoUninitialize();
    }
}

unsigned int audio_device_opened(const AudioDeviceCfg *args)
{
    AudioDevice *const device = args->device;
    device->mixer = args->mixer;
    audio_device_named(args);
    device->output = EMBED_NULL;
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->stopped, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->given, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->playing, 0u);
    device->open = platform_worker_started(&device->worker, windows_audio_run, device) ? 1u : 0u;
    return (device->open != 0u) ? AUDIO_READ : AUDIO_NO_DEVICE;
}

// The id and the name of the endpoint `endpoint` into `output`. The answer is 1, or 0 where the system gives no whole
// text
static int windows_audio_described(IMMDevice *endpoint, AudioOutput *output)
{
    LPWSTR id = EMBED_NULL;
    IPropertyStore *properties = EMBED_NULL;
    PROPVARIANT name = {0};
    int whole = SUCCEEDED(IMMDevice_GetId(endpoint, &id)) && platform_narrow(id, output->id, AUDIO_OUTPUT_BYTES) &&
                SUCCEEDED(IMMDevice_OpenPropertyStore(endpoint, STGM_READ, &properties)) &&
                SUCCEEDED(IPropertyStore_GetValue(properties, &s_name_key, &name)) && (name.vt == VT_LPWSTR) &&
                platform_narrow(name.pwszVal, output->name, AUDIO_OUTPUT_BYTES);
    (void)PropVariantClear(&name);
    if (properties != EMBED_NULL)
    {
        (void)IPropertyStore_Release(properties);
    }
    CoTaskMemFree(id);
    return whole;
}

unsigned int audio_device_listed(const AudioDeviceCfg *args)
{
    // the thread of the caller can have COM in another mode, which serves these calls too
    const HRESULT entered = CoInitializeEx(EMBED_NULL, COINIT_MULTITHREADED);
    IMMDeviceEnumerator *enumerator = EMBED_NULL;
    IMMDeviceCollection *outputs = EMBED_NULL;
    UINT most = 0u;
    unsigned int count = 0u;
    const int listed =
        SUCCEEDED(
            CoCreateInstance(&s_enumerator_class, EMBED_NULL, CLSCTX_ALL, &s_enumerator_id, (void **)&enumerator)) &&
        SUCCEEDED(IMMDeviceEnumerator_EnumAudioEndpoints(enumerator, eRender, DEVICE_STATE_ACTIVE, &outputs)) &&
        SUCCEEDED(IMMDeviceCollection_GetCount(outputs, &most));
    for (UINT at = 0u; listed && (at < most) && (count < AUDIO_OUTPUTS); at += 1u)
    {
        IMMDevice *endpoint = EMBED_NULL;
        if (SUCCEEDED(IMMDeviceCollection_Item(outputs, at, &endpoint)))
        {
            count += windows_audio_described(endpoint, &args->outputs_out[count]) ? 1u : 0u;
            (void)IMMDevice_Release(endpoint);
        }
    }
    if (outputs != EMBED_NULL)
    {
        (void)IMMDeviceCollection_Release(outputs);
    }
    if (enumerator != EMBED_NULL)
    {
        (void)IMMDeviceEnumerator_Release(enumerator);
    }
    if (SUCCEEDED(entered))
    {
        CoUninitialize();
    }
    return count;
}

void audio_device_closed(const AudioDeviceCfg *args)
{
    AudioDevice *const device = args->device;
    if (device->open == 0u)
    {
        return;
    }
    (void)EMBED_ATOMIC_EXCHANGE_32(&device->stopped, 1u);
    platform_worker_joined(&device->worker);
    device->open = 0u;
}
#endif
