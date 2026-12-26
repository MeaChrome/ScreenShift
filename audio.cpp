#include "devices.h"
#include "language.h"
#include <windows.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <functiondiscoverykeys_devpkey.h>
#include <audioclient.h>
#include <ks.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <cstring>

using Microsoft::WRL::ComPtr;

namespace {
// Windows does not publish IPolicyConfig. Keep all calls to this optional COM ABI here.
struct __declspec(uuid("870af99c-171d-4f9e-af0d-e63df40c2bc9")) PolicyClient;
struct __declspec(uuid("f8679f50-850a-41cf-9c72-430f290290c8")) Policy : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(PCWSTR,WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR,BOOL,WAVEFORMATEX**) = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat(PCWSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR,WAVEFORMATEX*,WAVEFORMATEX*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR,BOOL,INT64*,INT64*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR,INT64*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR,void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR,void*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR,const PROPERTYKEY&,PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR,const PROPERTYKEY&,PROPVARIANT*) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR,ERole) = 0;
};
ComPtr<Policy> policy() {
    ComPtr<Policy> p;
    CoCreateInstance(__uuidof(PolicyClient), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&p));
    return p;
}
ComPtr<IMMDeviceEnumerator> enumerator() {
    ComPtr<IMMDeviceEnumerator> e;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&e));
    return e;
}
std::wstring deviceId(IMMDevice *d) {
    LPWSTR raw = nullptr;
    if (!d || FAILED(d->GetId(&raw))) return {};
    std::wstring id = std::wstring(raw);
    CoTaskMemFree(raw);
    return id;
}
std::wstring standard(IMMDeviceEnumerator *e, ERole role) {
    ComPtr<IMMDevice> d;
    if (e) e->GetDefaultAudioEndpoint(eRender,role,&d);
    return deviceId(d.Get());
}
std::wstring failure(HRESULT hr) {
    wchar_t error[96]{};
    swprintf_s(error,i18n::audioError(),unsigned(hr));
    return error;
}
std::wstring unavailable() { return i18n::audioUnavailable(); }
}

std::vector<Output> outputs() {
    std::vector<Output> result;
    auto e = enumerator();
    ComPtr<IMMDeviceCollection> devices;
    if (!e || FAILED(e->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &devices))) return result;
    std::wstring current = standard(e.Get(), eMultimedia);
    UINT count = 0;
    devices->GetCount(&count);
    for (UINT i=0; i<count; ++i) {
        ComPtr<IMMDevice> device;
        ComPtr<IPropertyStore> props;
        if (FAILED(devices->Item(i,&device)) || FAILED(device->OpenPropertyStore(STGM_READ,&props))) continue;
        Output o;
        o.id = deviceId(device.Get());
        if (o.id.empty()) continue;
        o.current = o.id == current;
        PROPVARIANT value{};
        if (SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName,&value)) && value.vt == VT_LPWSTR)
            o.name = std::wstring(value.pwszVal);
        PropVariantClear(&value);
        if (SUCCEEDED(props->GetValue(PKEY_AudioEngine_DeviceFormat,&value)) && value.vt == VT_BLOB &&
            value.blob.cbSize >= sizeof(WAVEFORMATEX)) {
            WAVEFORMATEX fmt{};
            std::memcpy(&fmt,value.blob.pBlobData,sizeof(fmt));
            o.channels = fmt.nChannels;
        }
        PropVariantClear(&value);
        if (!o.name.empty()) result.push_back(o);
    }
    return result;
}

std::wstring setOutput(const std::wstring &id) {
    auto e = enumerator();
    auto p = policy();
    if (!e || !p || id.empty()) return unavailable();
    const auto &target = id;
    const auto previous = standard(e.Get(),eConsole);
    auto hr = p->SetDefaultEndpoint(target.c_str(),eConsole);
    if (FAILED(hr)) return failure(hr);
    hr = p->SetDefaultEndpoint(target.c_str(),eMultimedia);
    if (FAILED(hr)) {
        if (!previous.empty()) p->SetDefaultEndpoint(previous.c_str(),eConsole);
        return failure(hr);
    }
    return {};
}

static std::wstring channelFormat(const std::wstring &id, int channels, bool apply) {
    auto e = enumerator();
    auto p = policy();
    if (!e || !p || (apply && standard(e.Get(),eMultimedia) != id) || id.empty() || (channels != 2 && channels != 6))
        return unavailable();
    const auto &target = id;
    ComPtr<IMMDevice> d;
    ComPtr<IAudioClient> client;
    if (FAILED(e->GetDevice(target.c_str(),&d)) ||
        FAILED(d->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&client))) return unavailable();
    WAVEFORMATEX *raw = nullptr;
    HRESULT hr = p->GetDeviceFormat(target.c_str(), FALSE, &raw);
    if (FAILED(hr) || !raw) return failure(hr);
    WAVEFORMATEXTENSIBLE next{};
    bool pcm = raw->wFormatTag == WAVE_FORMAT_EXTENSIBLE && raw->cbSize == 22;
    if (pcm) {
        std::memcpy(&next,raw,sizeof(next));
        pcm = next.SubFormat == KSDATAFORMAT_SUBTYPE_PCM;
    } else if (raw->wFormatTag == WAVE_FORMAT_PCM) {
        next.Format = *raw;
        next.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        next.Format.cbSize = 22;
        next.Samples.wValidBitsPerSample = raw->wBitsPerSample;
        next.SubFormat = KSDATAFORMAT_SUBTYPE_PCM;
        pcm = true;
    }
    CoTaskMemFree(raw);
    if (!pcm) return i18n::noPcm();
    auto &fmt = next.Format;
    fmt.nChannels = WORD(channels);
    fmt.nBlockAlign = WORD(channels * fmt.wBitsPerSample / 8);
    fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
    next.dwChannelMask = channels == 2 ? KSAUDIO_SPEAKER_STEREO : KSAUDIO_SPEAKER_5POINT1;
    auto supported = [&] { return client->IsFormatSupported(AUDCLNT_SHAREMODE_EXCLUSIVE,&fmt,nullptr) == S_OK; };
    if (!supported()) {
        if (channels == 6) next.dwChannelMask = KSAUDIO_SPEAKER_5POINT1_SURROUND;
        if (channels == 2 || !supported()) return i18n::formatFailed();
    }
    if (!apply) return {};
    client.Reset();
    hr = p->SetDeviceFormat(target.c_str(), &fmt, nullptr);
    return FAILED(hr) ? failure(hr) : std::wstring();
}

std::wstring setChannels(const std::wstring &id, int channels) { return channelFormat(id, channels, true); }
std::wstring checkChannels(const std::wstring &id, int channels) { return channelFormat(id, channels, false); }
