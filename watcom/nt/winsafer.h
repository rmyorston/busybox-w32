/* <winsafer.h> for Open Watcom:  only what busybox-w32 needs */
#ifndef WATCOM_WINSAFER_H
#define WATCOM_WINSAFER_H 1

#include <windows.h>

DECLARE_HANDLE(SAFER_LEVEL_HANDLE);

#define SAFER_SCOPEID_MACHINE		1
#define SAFER_SCOPEID_USER		2

#define SAFER_LEVELID_DISALLOWED	0x00000
#define SAFER_LEVELID_UNTRUSTED		0x01000
#define SAFER_LEVELID_CONSTRAINED	0x10000
#define SAFER_LEVELID_NORMALUSER	0x20000
#define SAFER_LEVELID_FULLYTRUSTED	0x40000

#define SAFER_LEVEL_OPEN		1

/* Not in Open Watcom's import library:  see watcom/nt/imports.lnk */
BOOL WINAPI SaferCreateLevel(DWORD dwScopeId, DWORD dwLevelId,
		DWORD OpenFlags, SAFER_LEVEL_HANDLE *pLevelHandle,
		LPVOID lpReserved);
BOOL WINAPI SaferComputeTokenFromLevel(
		SAFER_LEVEL_HANDLE LevelHandle, HANDLE InAccessToken,
		PHANDLE OutAccessToken, DWORD dwFlags, LPVOID lpReserved);
BOOL WINAPI SaferCloseLevel(SAFER_LEVEL_HANDLE hLevelHandle);

#endif
