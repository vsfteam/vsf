#ifndef __WIN_UART_ACSL_CFGMGR32_H__
#define __WIN_UART_ACSL_CFGMGR32_H__

#include "SetupAPI.h"

#define CR_SUCCESS 0u

extern DWORD CM_Get_Device_IDA(DEVINST dnDevInst, LPSTR Buffer, DWORD BufferLen, DWORD ulFlags);
extern DWORD CM_Get_Parent(DEVINST *pdnDevInst, DEVINST dnDevInst, DWORD ulFlags);

#endif
