#ifndef __MOCK_WINDOWS_H__
#define __MOCK_WINDOWS_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int BOOL;
#define TRUE  1
#define FALSE 0

typedef unsigned char UCHAR;
typedef unsigned short USHORT;
typedef unsigned long ULONG;
typedef unsigned long DWORD;
typedef unsigned int UINT;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef intptr_t LRESULT;
typedef void *HANDLE;
typedef void *HWND;
typedef void *HINSTANCE;
typedef void *HDEVNOTIFY;
typedef void *PVOID;
typedef ULONG *PULONG;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef const char *LPCTSTR;

#define CALLBACK
#define TEXT(x) x

typedef LRESULT (CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);

typedef struct GUID {
    uint32_t Data1;
    uint16_t Data2;
    uint16_t Data3;
    uint8_t  Data4[8];
} GUID;

typedef struct OVERLAPPED {
    uintptr_t Internal;
    uintptr_t InternalHigh;
    uint32_t Offset;
    uint32_t OffsetHigh;
    HANDLE hEvent;
} OVERLAPPED, *LPOVERLAPPED;

typedef struct CRITICAL_SECTION {
    void *impl;
} CRITICAL_SECTION;

typedef struct WNDCLASS {
    HINSTANCE hInstance;
    LRESULT (CALLBACK *lpfnWndProc)(HWND, UINT, WPARAM, LPARAM);
    LPCSTR lpszClassName;
} WNDCLASS;

typedef struct MSG {
    HWND hwnd;
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
} MSG;

#define INVALID_HANDLE_VALUE    ((HANDLE)(intptr_t)-1)
#define GENERIC_READ            0x80000000u
#define GENERIC_WRITE           0x40000000u
#define FILE_SHARE_READ         0x00000001u
#define FILE_SHARE_WRITE        0x00000002u
#define OPEN_EXISTING           3u
#define FILE_FLAG_OVERLAPPED    0x40000000u

#define ERROR_INSUFFICIENT_BUFFER   122u
#define ERROR_NOT_ENOUGH_MEMORY     8u
#define ERROR_IO_PENDING            997u
#define WAIT_OBJECT_0               0u
#define WAIT_TIMEOUT                258u
#define INFINITE                    0xFFFFFFFFu

#define LPTR                        0x0040u
#define FORMAT_MESSAGE_ALLOCATE_BUFFER 0x0100u
#define FORMAT_MESSAGE_FROM_SYSTEM     0x1000u
#define FORMAT_MESSAGE_IGNORE_INSERTS  0x0200u
#define LANG_NEUTRAL                0x00u
#define SUBLANG_DEFAULT             0x01u
#define MAKELANGID(p, s)            ((((USHORT)(s)) << 10) | (USHORT)(p))

#define WM_CREATE                   0x0001u
#define WM_DESTROY                  0x0002u
#define WM_DEVICECHANGE             0x0219u
#define WS_OVERLAPPED               0x00000000u
#define CW_USEDEFAULT               ((int)0x80000000)

#define GetLastError                mock_win_GetLastError
#define SetLastError                mock_win_SetLastError
#define FormatMessageA              mock_win_FormatMessageA
#define LocalAlloc                  mock_win_LocalAlloc
#define LocalFree                   mock_win_LocalFree
#define CreateFileA                 mock_win_CreateFileA
#define CloseHandle                 mock_win_CloseHandle
#define CreateEvent                 mock_win_CreateEvent
#define ResetEvent                  mock_win_ResetEvent
#define WaitForSingleObject         mock_win_WaitForSingleObject
#define InitializeCriticalSection   mock_win_InitializeCriticalSection
#define EnterCriticalSection        mock_win_EnterCriticalSection
#define LeaveCriticalSection        mock_win_LeaveCriticalSection
#define DeleteCriticalSection       mock_win_DeleteCriticalSection
#define RegisterDeviceNotification  mock_win_RegisterDeviceNotification
#define UnregisterDeviceNotification mock_win_UnregisterDeviceNotification
#define DefWindowProc               mock_win_DefWindowProc
#define GetModuleHandle             mock_win_GetModuleHandle
#define RegisterClass               mock_win_RegisterClass
#define CreateWindow                mock_win_CreateWindow
#define GetMessage                  mock_win_GetMessage
#define TranslateMessage            mock_win_TranslateMessage
#define DispatchMessage             mock_win_DispatchMessage

extern DWORD GetLastError(void);
extern void SetLastError(DWORD err);
extern DWORD FormatMessageA(DWORD flags, const void *src, DWORD msgId, DWORD langId, LPSTR buf, DWORD size, void *args);
extern void *LocalAlloc(UINT flags, size_t bytes);
extern void *LocalFree(void *mem);
extern HANDLE CreateFileA(LPCSTR name, DWORD access, DWORD share, void *sa, DWORD disp, DWORD flags, HANDLE tmpl);
extern BOOL CloseHandle(HANDLE h);
extern HANDLE CreateEvent(void *sa, BOOL manualReset, BOOL initState, LPCSTR name);
extern BOOL ResetEvent(HANDLE hEvent);
extern DWORD WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds);

extern void InitializeCriticalSection(CRITICAL_SECTION *cs);
extern void EnterCriticalSection(CRITICAL_SECTION *cs);
extern void LeaveCriticalSection(CRITICAL_SECTION *cs);
extern void DeleteCriticalSection(CRITICAL_SECTION *cs);

extern HDEVNOTIFY RegisterDeviceNotification(HANDLE hRecipient, void *NotificationFilter, DWORD Flags);
extern BOOL UnregisterDeviceNotification(HDEVNOTIFY Handle);
extern LRESULT DefWindowProc(HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam);
extern HINSTANCE GetModuleHandle(LPCSTR lpModuleName);
extern USHORT RegisterClass(const WNDCLASS *lpWndClass);
extern HWND CreateWindow(LPCSTR cls, LPCSTR name, DWORD style, int x, int y, int w, int h, HWND parent, void *menu, HINSTANCE inst, void *param);
extern BOOL GetMessage(MSG *lpMsg, HWND hWnd, UINT minFilter, UINT maxFilter);
extern BOOL TranslateMessage(const MSG *lpMsg);
extern LRESULT DispatchMessage(const MSG *lpMsg);

#ifdef __cplusplus
}
#endif

#endif
