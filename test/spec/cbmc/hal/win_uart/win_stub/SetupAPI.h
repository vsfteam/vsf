#ifndef __WIN_UART_SPEC_SETUPAPI_H__
#define __WIN_UART_SPEC_SETUPAPI_H__

#include "Windows.h"

typedef void *HDEVINFO;
typedef DWORD DEVINST;

typedef struct _GUID {
    DWORD Data1;
} GUID;

typedef struct _SP_DEVINFO_DATA {
    DWORD   cbSize;
    DEVINST DevInst;
} SP_DEVINFO_DATA, *PSP_DEVINFO_DATA;

extern const GUID GUID_DEVINTERFACE_COMPORT;

#define DIGCF_PRESENT           0x00000002u
#define DIGCF_DEVICEINTERFACE   0x00000010u
#define DICS_FLAG_GLOBAL        0x00000001u
#define DIREG_DEV               0x00000001u
#define SPDRP_DEVICEDESC        0x00000000u
#define SPDRP_FRIENDLYNAME      0x0000000Cu

extern HDEVINFO SetupDiGetClassDevs(const GUID *ClassGuid, LPCSTR Enumerator,
                                    LPVOID hwndParent, DWORD Flags);
extern BOOL SetupDiEnumDeviceInfo(HDEVINFO DeviceInfoSet, DWORD MemberIndex,
                                  PSP_DEVINFO_DATA DeviceInfoData);
extern HKEY SetupDiOpenDevRegKey(HDEVINFO DeviceInfoSet, PSP_DEVINFO_DATA DeviceInfoData,
                                 DWORD Scope, DWORD HwProfile, DWORD KeyType, DWORD samDesired);
extern BOOL SetupDiGetDeviceRegistryPropertyA(HDEVINFO DeviceInfoSet,
                                              PSP_DEVINFO_DATA DeviceInfoData,
                                              DWORD Property, LPDWORD PropertyRegDataType,
                                              PBYTE PropertyBuffer, DWORD PropertyBufferSize,
                                              LPDWORD RequiredSize);
extern BOOL SetupDiDestroyDeviceInfoList(HDEVINFO DeviceInfoSet);

#endif
