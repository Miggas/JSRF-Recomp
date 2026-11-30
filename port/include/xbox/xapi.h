/* port/include/xbox/xapi.h -- the Xbox runtime the titles call besides Win32: controllers, memory
   units, saves, launching, the console's settings and the save signatures. Written for the native port. */
#ifndef PORT_XAPI_H
#define PORT_XAPI_H

typedef struct XPP_DEVICE_TYPE { ULONG Reserved[3]; } XPP_DEVICE_TYPE, *PXPP_DEVICE_TYPE;
typedef struct XDEVICE_PREALLOC_TYPE { PXPP_DEVICE_TYPE DeviceType; DWORD dwPreallocCount; } XDEVICE_PREALLOC_TYPE, *PXDEVICE_PREALLOC_TYPE;

#ifdef __cplusplus
extern "C" {
#endif
extern XPP_DEVICE_TYPE XDEVICE_TYPE_GAMEPAD_TABLE;
extern XPP_DEVICE_TYPE XDEVICE_TYPE_MEMORY_UNIT_TABLE;
extern XPP_DEVICE_TYPE XDEVICE_TYPE_VOICE_MICROPHONE_TABLE;
extern XPP_DEVICE_TYPE XDEVICE_TYPE_VOICE_HEADPHONE_TABLE;
#ifdef __cplusplus
}
#endif
#define XDEVICE_TYPE_GAMEPAD      (&XDEVICE_TYPE_GAMEPAD_TABLE)
#define XDEVICE_TYPE_MEMORY_UNIT  (&XDEVICE_TYPE_MEMORY_UNIT_TABLE)

#define XDEVICE_PORT0 0
#define XDEVICE_PORT1 1
#define XDEVICE_PORT2 2
#define XDEVICE_PORT3 3
#define XGetPortCount() 4
#define XDEVICE_NO_SLOT     0
#define XDEVICE_TOP_SLOT    0
#define XDEVICE_BOTTOM_SLOT 1

typedef struct XINPUT_GAMEPAD {
	WORD wButtons; BYTE bAnalogButtons[8];
	SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY;
} XINPUT_GAMEPAD, *PXINPUT_GAMEPAD;
typedef struct XINPUT_STATE { DWORD dwPacketNumber; XINPUT_GAMEPAD Gamepad; } XINPUT_STATE, *PXINPUT_STATE;
typedef struct XINPUT_RUMBLE { WORD wLeftMotorSpeed; WORD wRightMotorSpeed; } XINPUT_RUMBLE, *PXINPUT_RUMBLE;
#pragma pack(push, 1)
typedef struct XINPUT_FEEDBACK_HEADER { DWORD dwStatus; HANDLE hEvent; BYTE Reserved[58]; } XINPUT_FEEDBACK_HEADER;
typedef struct XINPUT_FEEDBACK { XINPUT_FEEDBACK_HEADER Header; union { XINPUT_RUMBLE Rumble; }; } XINPUT_FEEDBACK, *PXINPUT_FEEDBACK;
typedef struct XINPUT_CAPABILITIES {
	BYTE SubType; WORD Reserved;
	union { XINPUT_GAMEPAD Gamepad; } In;
	union { XINPUT_RUMBLE Rumble; } Out;
} XINPUT_CAPABILITIES, *PXINPUT_CAPABILITIES;
#pragma pack(pop)
typedef struct XINPUT_POLLING_PARAMETERS {
	BYTE fAutoPoll : 1; BYTE fInterruptOut : 1; BYTE ReservedMBZ1 : 6;
	BYTE bInputInterval; BYTE bOutputInterval; BYTE ReservedMBZ2;
} XINPUT_POLLING_PARAMETERS, *PXINPUT_POLLING_PARAMETERS;

#define XINPUT_GAMEPAD_DPAD_UP        0x0001
#define XINPUT_GAMEPAD_DPAD_DOWN      0x0002
#define XINPUT_GAMEPAD_DPAD_LEFT      0x0004
#define XINPUT_GAMEPAD_DPAD_RIGHT     0x0008
#define XINPUT_GAMEPAD_START          0x0010
#define XINPUT_GAMEPAD_BACK           0x0020
#define XINPUT_GAMEPAD_LEFT_THUMB     0x0040
#define XINPUT_GAMEPAD_RIGHT_THUMB    0x0080
#define XINPUT_GAMEPAD_A 0
#define XINPUT_GAMEPAD_B 1
#define XINPUT_GAMEPAD_X 2
#define XINPUT_GAMEPAD_Y 3
#define XINPUT_GAMEPAD_BLACK 4
#define XINPUT_GAMEPAD_WHITE 5
#define XINPUT_GAMEPAD_LEFT_TRIGGER 6
#define XINPUT_GAMEPAD_RIGHT_TRIGGER 7

typedef struct LAUNCH_DATA { BYTE Data[3072]; } LAUNCH_DATA, *PLAUNCH_DATA;
typedef struct LD_LAUNCH_DASHBOARD {
	DWORD dwReason; DWORD dwContext; DWORD dwParameter1; DWORD dwParameter2; BYTE Reserved[3072 - 16];
} LD_LAUNCH_DASHBOARD, *PLD_LAUNCH_DASHBOARD;
#define XLD_LAUNCH_DASHBOARD_MAIN_MENU     0
#define XLD_LAUNCH_DASHBOARD_ERROR         1
#define XLD_LAUNCH_DASHBOARD_MEMORY        2
#define XLD_LAUNCH_DASHBOARD_SETTINGS      3
#define XLD_LAUNCH_DASHBOARD_MUSIC         4
#define LDT_FROM_DASHBOARD 2
#define LDT_TITLE 0

typedef struct XCALCSIG_SIGNATURE { BYTE Signature[20]; } XCALCSIG_SIGNATURE, *PXCALCSIG_SIGNATURE;
#define XCALCSIG_SIGNATURE_SIZE 20
#define XCALCSIG_FLAG_NON_ROAMABLE 0x00000001

#define XC_VIDEO_STANDARD_NTSC_M 1
#define XC_VIDEO_STANDARD_NTSC_J 2
#define XC_VIDEO_STANDARD_PAL_I  3
#define XC_VIDEO_FLAGS_WIDESCREEN 0x00000001
#define XC_VIDEO_FLAGS_HDTV_720p  0x00000002
#define XC_VIDEO_FLAGS_HDTV_1080i 0x00000004
#define XC_VIDEO_FLAGS_HDTV_480p  0x00000008
#define XC_VIDEO_FLAGS_LETTERBOX  0x00000010
#define XC_VIDEO_FLAGS_PAL_60Hz   0x00000040
#define XC_AUDIO_FLAGS_STEREO     0x00000000
#define XC_AUDIO_FLAGS_MONO       0x00000001
#define XC_AUDIO_FLAGS_SURROUND   0x00000002

#ifdef __cplusplus
extern "C" {
#endif
VOID   WINAPI XInitDevices(DWORD dwPreallocTypeCount, PXDEVICE_PREALLOC_TYPE PreallocTypes);
DWORD  WINAPI XGetDevices(PXPP_DEVICE_TYPE DeviceType);
BOOL   WINAPI XGetDeviceChanges(PXPP_DEVICE_TYPE DeviceType, PDWORD pdwInsertions, PDWORD pdwRemovals);
HANDLE WINAPI XInputOpen(PXPP_DEVICE_TYPE DeviceType, DWORD dwPort, DWORD dwSlot, PXINPUT_POLLING_PARAMETERS pPollingParameters);
VOID   WINAPI XInputClose(HANDLE hDevice);
DWORD  WINAPI XInputPoll(HANDLE hDevice);
DWORD  WINAPI XInputGetState(HANDLE hDevice, PXINPUT_STATE pState);
DWORD  WINAPI XInputSetState(HANDLE hDevice, PXINPUT_FEEDBACK pFeedback);
DWORD  WINAPI XInputGetCapabilities(HANDLE hDevice, PXINPUT_CAPABILITIES pCapabilities);

DWORD  WINAPI XMountMUA(DWORD dwPort, DWORD dwSlot, PCHAR pchDrive);
DWORD  WINAPI XUnmountMU(DWORD dwPort, DWORD dwSlot);
DWORD  WINAPI XCreateSaveGame(LPCSTR lpRootPathName, LPCWSTR lpSaveGameName, DWORD dwCreationDisposition, DWORD dwCreateOptions, LPSTR lpPathBuffer, UINT uSize);
DWORD  WINAPI XDeleteSaveGame(LPCSTR lpRootPathName, LPCWSTR lpSaveGameName);
DWORD  WINAPI XGetDiskSectorSize(LPCSTR lpRootPathName);

DWORD  WINAPI XLaunchNewImageA(LPCSTR lpTitlePath, PLAUNCH_DATA pLaunchData);
#define XLaunchNewImage XLaunchNewImageA
DWORD  WINAPI XGetLaunchInfo(PDWORD pdwLaunchDataType, PLAUNCH_DATA pLaunchData);

DWORD  WINAPI XGetVideoStandard(void);
DWORD  WINAPI XGetVideoFlags(void);
DWORD  WINAPI XGetAudioFlags(void);
DWORD  WINAPI XGetAVPack(void);
DWORD  WINAPI XGetLanguage(void);
DWORD  WINAPI XGetGameRegion(void);

HANDLE WINAPI XCalculateSignatureBegin(DWORD dwFlags);
DWORD  WINAPI XCalculateSignatureUpdate(HANDLE hCalcSig, const BYTE *pbData, ULONG cbData);
DWORD  WINAPI XCalculateSignatureEnd(HANDLE hCalcSig, PXCALCSIG_SIGNATURE pSignature);

PVOID  WINAPI XLoadSectionA(LPCSTR pSectionName);
BOOL   WINAPI XFreeSectionA(LPCSTR pSectionName);
#define XLoadSection XLoadSectionA
#define XFreeSection XFreeSectionA
#ifdef __cplusplus
}
#endif

#endif
