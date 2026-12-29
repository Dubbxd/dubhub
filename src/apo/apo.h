// SPDX-License-Identifier: GPL-3.0-only
// Interfaces de filtros de audio de Windows (APO). MinGW no trae audioenginebaseapo.h
#pragma once
#include <mmsystem.h>
#include <mmreg.h>
#include <audioapotypes.h>
struct UNCOMPRESSEDAUDIOFORMAT { GUID guidFormatType; DWORD dwSamplesPerFrame, dwBytesPerSampleContainer, dwValidBitsPerSample; float fFramesPerSecond; DWORD dwChannelMask; };
struct IAudioMediaType : IUnknown {
    virtual HRESULT __stdcall IsCompressedFormat(BOOL* b) = 0; virtual HRESULT __stdcall IsEqual(IAudioMediaType* o, DWORD* flags) = 0;
    virtual const WAVEFORMATEX* __stdcall GetAudioFormat() = 0; virtual HRESULT __stdcall GetUncompressedAudioFormat(UNCOMPRESSEDAUDIOFORMAT* f) = 0;
};
struct APO_CONNECTION_DESCRIPTOR { int Type; UINT_PTR pBuffer; UINT32 u32MaxFrameCount; IAudioMediaType* pFormat; UINT32 u32Signature; };
struct APO_REG_PROPERTIES { CLSID clsid; int Flags; WCHAR szFriendlyName[256], szCopyrightInfo[256]; UINT32 u32MajorVersion, u32MinorVersion, u32MinInputConnections, u32MaxInputConnections, u32MinOutputConnections, u32MaxOutputConnections, u32MaxInstances, u32NumAPOInterfaces; IID iidAPOInterfaceList[1]; };
struct IAudioProcessingObject : IUnknown {
    virtual HRESULT __stdcall Reset() = 0; virtual HRESULT __stdcall GetLatency(HNSTIME* t) = 0; virtual HRESULT __stdcall GetRegistrationProperties(APO_REG_PROPERTIES** p) = 0; virtual HRESULT __stdcall Initialize(UINT32 n, BYTE* d) = 0;
    virtual HRESULT __stdcall IsInputFormatSupported(IAudioMediaType* other, IAudioMediaType* want, IAudioMediaType** ok) = 0; virtual HRESULT __stdcall IsOutputFormatSupported(IAudioMediaType* other, IAudioMediaType* want, IAudioMediaType** ok) = 0; virtual HRESULT __stdcall GetInputChannelCount(UINT32* n) = 0;
};
struct IAudioProcessingObjectRT : IUnknown {
    virtual void __stdcall APOProcess(UINT32 ni, APO_CONNECTION_PROPERTY** in, UINT32 no, APO_CONNECTION_PROPERTY** out) = 0; virtual UINT32 __stdcall CalcInputFrames(UINT32 n) = 0; virtual UINT32 __stdcall CalcOutputFrames(UINT32 n) = 0;
};
struct IAudioProcessingObjectConfiguration : IUnknown { virtual HRESULT __stdcall LockForProcess(UINT32 ni, APO_CONNECTION_DESCRIPTOR** in, UINT32 no, APO_CONNECTION_DESCRIPTOR** out) = 0; virtual HRESULT __stdcall UnlockForProcess() = 0; };
struct IAudioSystemEffects : IUnknown {};
static const IID IID_Media = {0x4E997F73, 0xB71F, 0x4798, {0x87, 0x3B, 0xED, 0x7D, 0xFC, 0xF1, 0x5B, 0x4D}}, IID_Apo = {0xFD7F2B29, 0x24D0, 0x4B5C, {0xB1, 0x77, 0x59, 0x2C, 0x39, 0xF9, 0xCA, 0x10}}, IID_ApoRT = {0x9E1D6A6D, 0xDDBC, 0x4E95, {0xA4, 0xC7, 0xAD, 0x64, 0xBA, 0x37, 0x84, 0x6C}},
    IID_ApoCfg = {0x0E5ED805, 0xABA6, 0x49C3, {0x8F, 0x9A, 0x2B, 0x8C, 0x88, 0x9C, 0x4F, 0xA8}}, IID_Fx = {0x5FA00F27, 0xADD6, 0x499A, {0x8A, 0x9D, 0x6B, 0x98, 0x52, 0x1F, 0xA7, 0x5B}}, CLSID_Dubhuv = {0x7C0E5B1A, 0x3D64, 0x4F0B, {0x9A, 0x52, 0xD6, 0x1B, 0x8E, 0x47, 0xF3, 0x20}};
static const CLSID CLSID_Tone = {0x7C0E5B1A, 0x3D64, 0x4F0B, {0x9A, 0x52, 0xD6, 0x1B, 0x8E, 0x47, 0xF3, 0x21}};
const HRESULT APO_ALREADY = (HRESULT)0x887D0001, APO_NOTINIT = (HRESULT)0x887D0002, APO_FORMAT = (HRESULT)0x887D0003, APO_UNLOCKED = (HRESULT)0x887D0006, APO_CONNECTIONS = (HRESULT)0x887D0007, APO_LOCKED = (HRESULT)0x887D000A;
