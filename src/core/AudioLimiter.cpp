#include "core/AudioLimiter.h"

#include "core/AudioLogic.h"

#include <objbase.h>
#include <xapo.h>

#include <cstring>
#include <cwchar>
#include <new>

// (it implements IXAPO directly and does not use xapobase.lib, which clashes with the C runtime of a normal project: LNK2005 _setusermatherr / frexp)

namespace
{
class __declspec(uuid("5C0A2F7E-6E44-4B8A-9C51-2D2B7B1F0A11")) OutputLimiterXapo : public IXAPO
{
public:
    OutputLimiterXapo() = default;

    // ---- IUnknown
    STDMETHOD(QueryInterface)(REFIID iid, void** object) override
    {
        if (object == nullptr) return E_POINTER;
        if (IsEqualIID(iid, __uuidof(IXAPO)) || IsEqualIID(iid, __uuidof(IUnknown)))
        {
            *object = static_cast<IXAPO*>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHOD_(ULONG, AddRef)() override
    {
        return static_cast<ULONG>(InterlockedIncrement(&m_Ref));
    }
    STDMETHOD_(ULONG, Release)() override
    {
        const LONG n = InterlockedDecrement(&m_Ref);
        if (n == 0) delete this;
        return static_cast<ULONG>(n);
    }

    // ---- IXAPO
    STDMETHOD(GetRegistrationProperties)(XAPO_REGISTRATION_PROPERTIES** properties) override
    {
        if (properties == nullptr) return E_POINTER;
        // (XAudio2 frees it with CoTaskMemFree)
        *properties = static_cast<XAPO_REGISTRATION_PROPERTIES*>(CoTaskMemAlloc(sizeof(XAPO_REGISTRATION_PROPERTIES)));
        if (*properties == nullptr) return E_OUTOFMEMORY;
        std::memset(*properties, 0, sizeof(XAPO_REGISTRATION_PROPERTIES));
        (*properties)->clsid = __uuidof(OutputLimiterXapo);
        wcscpy_s((*properties)->FriendlyName, L"Output limiter");
        wcscpy_s((*properties)->CopyrightInfo, L"-");
        (*properties)->MajorVersion = 1;
        (*properties)->MinorVersion = 0;
        (*properties)->Flags = XAPO_FLAG_CHANNELS_MUST_MATCH | XAPO_FLAG_FRAMERATE_MUST_MATCH | XAPO_FLAG_BITSPERSAMPLE_MUST_MATCH | XAPO_FLAG_BUFFERCOUNT_MUST_MATCH
                               | XAPO_FLAG_INPLACE_SUPPORTED;
        (*properties)->MinInputBufferCount = 1;
        (*properties)->MaxInputBufferCount = 1;
        (*properties)->MinOutputBufferCount = 1;
        (*properties)->MaxOutputBufferCount = 1;
        return S_OK;
    }
    STDMETHOD(IsInputFormatSupported)(const WAVEFORMATEX*, const WAVEFORMATEX* requested, WAVEFORMATEX** supported) override
    {
        if (supported != nullptr) *supported = nullptr;
        return FormatOk(requested);
    }
    STDMETHOD(IsOutputFormatSupported)(const WAVEFORMATEX*, const WAVEFORMATEX* requested, WAVEFORMATEX** supported) override
    {
        if (supported != nullptr) *supported = nullptr;
        return FormatOk(requested);
    }
    STDMETHOD(Initialize)(const void*, UINT32) override
    {
        return S_OK;
    }
    STDMETHOD_(void, Reset)() override
    {
        m_Limiter.Reset();
    }
    STDMETHOD(LockForProcess)(UINT32 inputCount, const XAPO_LOCKFORPROCESS_PARAMETERS* inputParameters, UINT32 outputCount,
                              const XAPO_LOCKFORPROCESS_PARAMETERS* outputParameters) override
    {
        if (inputCount != 1 || outputCount != 1 || inputParameters == nullptr || outputParameters == nullptr || inputParameters[0].pFormat == nullptr) return E_INVALIDARG;
        const HRESULT hr = FormatOk(inputParameters[0].pFormat);
        if (FAILED(hr)) return hr;
        m_Limiter.Configure(static_cast<int>(inputParameters[0].pFormat->nChannels), static_cast<int>(inputParameters[0].pFormat->nSamplesPerSec));
        return S_OK;
    }
    STDMETHOD_(void, UnlockForProcess)() override {}
    STDMETHOD_(void, Process)(UINT32, const XAPO_PROCESS_BUFFER_PARAMETERS* inputParameters, UINT32, XAPO_PROCESS_BUFFER_PARAMETERS* outputParameters, BOOL isEnabled) override
    {
        outputParameters[0].ValidFrameCount = inputParameters[0].ValidFrameCount;
        outputParameters[0].BufferFlags = inputParameters[0].BufferFlags;
        if (inputParameters[0].BufferFlags == XAPO_BUFFER_SILENT)
        {
            m_Limiter.Reset(); // (the buffer of a silent frame is not to be read)
            return;
        }
        if (outputParameters[0].pBuffer != inputParameters[0].pBuffer)
        {
            // (not in place: copy; the flag XAPO_FLAG_INPLACE_SUPPORTED lets XAudio2 give us one buffer, but it may give two)
            std::memcpy(outputParameters[0].pBuffer, inputParameters[0].pBuffer, static_cast<size_t>(inputParameters[0].ValidFrameCount) * m_FrameBytes);
        }
        if (!isEnabled) return;
        m_Limiter.Process(static_cast<float*>(outputParameters[0].pBuffer), static_cast<int>(inputParameters[0].ValidFrameCount));
    }
    STDMETHOD_(UINT32, CalcInputFrames)(UINT32 outputFrames) override
    {
        return outputFrames;
    }
    STDMETHOD_(UINT32, CalcOutputFrames)(UINT32 inputFrames) override
    {
        return inputFrames;
    }

private:
    // the mixer of XAudio2 works in 32 bit float: that is all that the limiter takes
    HRESULT FormatOk(const WAVEFORMATEX* format)
    {
        if (format == nullptr) return E_POINTER;
        const bool isFloat = format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT || format->wFormatTag == WAVE_FORMAT_EXTENSIBLE;
        if (!isFloat || format->wBitsPerSample != 32 || format->nChannels < 1 || format->nChannels > static_cast<WORD>(AudioLogic::LookaheadLimiter::MAX_CHANNELS))
            return XAPO_E_FORMAT_UNSUPPORTED;
        m_FrameBytes = static_cast<size_t>(format->nChannels) * sizeof(float);
        return S_OK;
    }

    volatile LONG m_Ref = 1;
    size_t m_FrameBytes = 8;
    AudioLogic::LookaheadLimiter m_Limiter;
};
}

bool AudioLimiter::Attach(IXAudio2MasteringVoice* voice, UINT32 channels)
{
    if (voice == nullptr) return false;
    OutputLimiterXapo* xapo = new (std::nothrow) OutputLimiterXapo();
    if (xapo == nullptr) return false;
    XAUDIO2_EFFECT_DESCRIPTOR descriptor{};
    descriptor.pEffect = static_cast<IXAPO*>(xapo);
    descriptor.InitialState = TRUE;
    descriptor.OutputChannels = channels;
    XAUDIO2_EFFECT_CHAIN chain{1, &descriptor};
    const HRESULT hr = voice->SetEffectChain(&chain);
    xapo->Release(); // (the voice holds it now)
    return SUCCEEDED(hr);
}
