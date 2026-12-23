#ifndef __MOCK_DBT_H__
#define __MOCK_DBT_H__

#include <Windows.h>

#define DBT_DEVTYP_DEVICEINTERFACE          0x00000005u
#define DEVICE_NOTIFY_WINDOW_HANDLE         0x00000000u
#define DEVICE_NOTIFY_ALL_INTERFACE_CLASSES 0x00000004u

typedef struct DEV_BROADCAST_DEVICEINTERFACE {
    DWORD dbcc_size;
    DWORD dbcc_devicetype;
    DWORD dbcc_reserved;
    GUID dbcc_classguid;
    char dbcc_name[1];
} DEV_BROADCAST_DEVICEINTERFACE;

#endif
