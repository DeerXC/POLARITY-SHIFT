// A stand-in for <xapo.h>: the interface that the limiter of the game implements (core/AudioLimiter.cpp).
#pragma once
#include <xaudio2.h>
#define STDMETHOD(name) virtual HRESULT name
#define STDMETHOD_(type, name) virtual type name
#define XAPO_E_FORMAT_UNSUPPORTED ((HRESULT)0x88970001u)
#define XAPO_FLAG_CHANNELS_MUST_MATCH 0x1
#define XAPO_FLAG_FRAMERATE_MUST_MATCH 0x2
#define XAPO_FLAG_BITSPERSAMPLE_MUST_MATCH 0x4
#define XAPO_FLAG_BUFFERCOUNT_MUST_MATCH 0x8
#define XAPO_FLAG_INPLACE_SUPPORTED 0x10
enum XAPO_BUFFER_FLAGS
{
    XAPO_BUFFER_SILENT = 0,
    XAPO_BUFFER_VALID = 1
};
struct XAPO_REGISTRATION_PROPERTIES
{
    CLSID clsid;
    wchar_t FriendlyName[256];
    wchar_t CopyrightInfo[256];
    UINT32 MajorVersion;
    UINT32 MinorVersion;
    UINT32 Flags;
    UINT32 MinInputBufferCount;
    UINT32 MaxInputBufferCount;
    UINT32 MinOutputBufferCount;
    UINT32 MaxOutputBufferCount;
};
struct XAPO_LOCKFORPROCESS_PARAMETERS
{
    const WAVEFORMATEX* pFormat;
    UINT32 MaxFrameCount;
};
struct XAPO_PROCESS_BUFFER_PARAMETERS
{
    void* pBuffer;
    XAPO_BUFFER_FLAGS BufferFlags;
    UINT32 ValidFrameCount;
};
struct IXAPO : public IUnknown
{
    virtual HRESULT GetRegistrationProperties(XAPO_REGISTRATION_PROPERTIES**) = 0;
    virtual HRESULT IsInputFormatSupported(const WAVEFORMATEX*, const WAVEFORMATEX*, WAVEFORMATEX**) = 0;
    virtual HRESULT IsOutputFormatSupported(const WAVEFORMATEX*, const WAVEFORMATEX*, WAVEFORMATEX**) = 0;
    virtual HRESULT Initialize(const void*, UINT32) = 0;
    virtual void Reset() = 0;
    virtual HRESULT LockForProcess(UINT32, const XAPO_LOCKFORPROCESS_PARAMETERS*, UINT32, const XAPO_LOCKFORPROCESS_PARAMETERS*) = 0;
    virtual void UnlockForProcess() = 0;
    virtual void Process(UINT32, const XAPO_PROCESS_BUFFER_PARAMETERS*, UINT32, XAPO_PROCESS_BUFFER_PARAMETERS*, BOOL) = 0;
    virtual UINT32 CalcInputFrames(UINT32) = 0;
    virtual UINT32 CalcOutputFrames(UINT32) = 0;
};
