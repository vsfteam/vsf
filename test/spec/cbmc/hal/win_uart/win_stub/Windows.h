#ifndef __WIN_UART_SPEC_WINDOWS_H__
#define __WIN_UART_SPEC_WINDOWS_H__

#include <stddef.h>
#include <stdint.h>

typedef void *HANDLE;
typedef void *HKEY;
typedef int BOOL;
typedef uint8_t BYTE;
typedef uint8_t *PBYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef uint32_t *LPDWORD;
typedef long LONG;
typedef uintptr_t ULONG_PTR;
typedef void *LPVOID;
typedef const void *LPCVOID;
typedef const char *LPCSTR;
typedef char *LPSTR;

#define TRUE                    1
#define FALSE                   0
#define INVALID_HANDLE_VALUE    ((HANDLE)(intptr_t)-1)
#define MAXDWORD                0xFFFFFFFFu

#define GENERIC_READ            0x80000000u
#define GENERIC_WRITE           0x40000000u
#define OPEN_EXISTING           3u
#define FILE_ATTRIBUTE_NORMAL   0x80u
#define FILE_FLAG_OVERLAPPED    0x40000000u

#define NOPARITY                0u
#define ODDPARITY               1u
#define EVENPARITY              2u

#define ONESTOPBIT              0u
#define ONE5STOPBITS            1u
#define TWOSTOPBITS             2u

#define DTR_CONTROL_DISABLE     0u
#define RTS_CONTROL_DISABLE     0u
#define RTS_CONTROL_HANDSHAKE   2u

#define PURGE_TXCLEAR           0x0004u
#define PURGE_RXCLEAR           0x0008u
#define EV_RXCHAR               0x0001u

#define ERROR_SUCCESS           0L
#define ERROR_IO_PENDING        997u
#define ERROR_IO_INCOMPLETE     996u
#define WAIT_IO_COMPLETION      0x000000C0u
#define WAIT_TIMEOUT            258u

#define CP_ACP                  0u
#define CP_UTF8                 65001u
#define KEY_READ                0x20019u

typedef struct _DCB {
    DWORD DCBlength;
    DWORD BaudRate;
    DWORD fBinary;
    DWORD fParity;
    DWORD fOutxCtsFlow;
    DWORD fOutxDsrFlow;
    DWORD fDtrControl;
    DWORD fDsrSensitivity;
    DWORD fOutX;
    DWORD fInX;
    DWORD fErrorChar;
    DWORD fNull;
    DWORD fRtsControl;
    DWORD fAbortOnError;
    BYTE  ByteSize;
    BYTE  Parity;
    BYTE  StopBits;
} DCB, *LPDCB;

typedef struct _COMMTIMEOUTS {
    DWORD ReadIntervalTimeout;
    DWORD ReadTotalTimeoutMultiplier;
    DWORD ReadTotalTimeoutConstant;
    DWORD WriteTotalTimeoutMultiplier;
    DWORD WriteTotalTimeoutConstant;
} COMMTIMEOUTS, *LPCOMMTIMEOUTS;

typedef struct _COMSTAT {
    DWORD cbInQue;
    DWORD cbOutQue;
} COMSTAT, *LPCOMSTAT;

typedef struct _OVERLAPPED {
    ULONG_PTR Internal;
    ULONG_PTR InternalHigh;
    DWORD     Offset;
    DWORD     OffsetHigh;
    HANDLE    hEvent;
} OVERLAPPED, *LPOVERLAPPED;

extern HANDLE CreateFileA(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode,
                          LPVOID lpSecurityAttributes, DWORD dwCreationDisposition,
                          DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
extern BOOL CloseHandle(HANDLE hObject);
extern BOOL GetCommState(HANDLE hFile, LPDCB lpDCB);
extern BOOL SetCommState(HANDLE hFile, LPDCB lpDCB);
extern BOOL SetCommTimeouts(HANDLE hFile, LPCOMMTIMEOUTS lpCommTimeouts);
extern BOOL PurgeComm(HANDLE hFile, DWORD dwFlags);
extern BOOL ClearCommError(HANDLE hFile, LPDWORD lpErrors, LPCOMSTAT lpStat);
extern BOOL SetCommMask(HANDLE hFile, DWORD dwEvtMask);
extern BOOL WaitCommEvent(HANDLE hFile, LPDWORD lpEvtMask, LPOVERLAPPED lpOverlapped);
extern BOOL ReadFile(HANDLE hFile, LPVOID lpBuffer, DWORD nNumberOfBytesToRead,
                     LPDWORD lpNumberOfBytesRead, LPOVERLAPPED lpOverlapped);
extern BOOL WriteFile(HANDLE hFile, LPCVOID lpBuffer, DWORD nNumberOfBytesToWrite,
                      LPDWORD lpNumberOfBytesWritten, LPOVERLAPPED lpOverlapped);
extern BOOL GetOverlappedResultEx(HANDLE hFile, LPOVERLAPPED lpOverlapped,
                                  LPDWORD lpNumberOfBytesTransferred,
                                  DWORD dwMilliseconds, BOOL bAlertable);
extern HANDLE CreateEvent(LPVOID lpEventAttributes, BOOL bManualReset,
                          BOOL bInitialState, LPCSTR lpName);
extern BOOL ResetEvent(HANDLE hEvent);
extern BOOL CancelIoEx(HANDLE hFile, LPOVERLAPPED lpOverlapped);
extern DWORD GetLastError(void);
extern BOOL SwitchToThread(void);

extern int MultiByteToWideChar(unsigned int CodePage, DWORD dwFlags, LPCSTR lpMultiByteStr,
                               int cbMultiByte, wchar_t *lpWideCharStr, int cchWideChar);
extern int WideCharToMultiByte(unsigned int CodePage, DWORD dwFlags, const wchar_t *lpWideCharStr,
                               int cchWideChar, LPSTR lpMultiByteStr, int cbMultiByte,
                               LPCSTR lpDefaultChar, BOOL *lpUsedDefaultChar);
extern LONG RegQueryValueExA(HKEY hKey, LPCSTR lpValueName, LPDWORD lpReserved,
                             LPDWORD lpType, PBYTE lpData, LPDWORD lpcbData);
extern LONG RegCloseKey(HKEY hKey);

#endif
