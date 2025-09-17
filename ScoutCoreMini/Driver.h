#pragma once
#pragma once
#include <fltKernel.h>
#include <ntstrsafe.h>

#ifdef __cplusplus
extern "C" {
#endif

	// ==== 定数/型 ====
#define SC_PORT_NAME  L"\\ScoutCorePort"
#define SC_PATH_MAX   1024

	typedef struct _SC_EVENT {
		LARGE_INTEGER Timestamp;
		ULONG         ProcessId;
		ULONG         Operation; // 1=Create 2=Write 3=Rename 4=Delete
		ULONG         Flags;     // 0=OK, 1=Fail
		WCHAR         Path[SC_PATH_MAX];
	} SC_EVENT, * PSC_EVENT;

	// ==== グローバル ====
	extern PFLT_FILTER gFilterHandle;
	extern PFLT_PORT   gServerPort;
	extern PFLT_PORT   gClientPort;

	// ==== ミニフィルタ Unload ====
	NTSTATUS FLTAPI
		MiniUnload(
			_In_ FLT_FILTER_UNLOAD_FLAGS Flags
		);

	// ==== コールバック（Pre/Post） ====
	// Create
	FLT_PREOP_CALLBACK_STATUS
		MiniPreCreate(
			_Inout_ PFLT_CALLBACK_DATA Data,
			_In_    PCFLT_RELATED_OBJECTS FltObjects,
			_Flt_CompletionContext_Outptr_ PVOID* CompletionContext
		);

	FLT_POSTOP_CALLBACK_STATUS
		MiniPostCreate(
			_Inout_ PFLT_CALLBACK_DATA Data,
			_In_    PCFLT_RELATED_OBJECTS FltObjects,
			_In_opt_ PVOID CompletionContext,
			_In_    FLT_POST_OPERATION_FLAGS Flags
		);

	// Write
	FLT_PREOP_CALLBACK_STATUS
		MiniPreWrite(
			_Inout_ PFLT_CALLBACK_DATA Data,
			_In_    PCFLT_RELATED_OBJECTS FltObjects,
			_Flt_CompletionContext_Outptr_ PVOID* CompletionContext
		);

	FLT_POSTOP_CALLBACK_STATUS
		MiniPostWrite(
			_Inout_ PFLT_CALLBACK_DATA Data,
			_In_    PCFLT_RELATED_OBJECTS FltObjects,
			_In_opt_ PVOID CompletionContext,
			_In_    FLT_POST_OPERATION_FLAGS Flags
		);

	// SetInformation (Rename/Delete 検出)
	FLT_PREOP_CALLBACK_STATUS
		MiniPreSetInfo(
			_Inout_ PFLT_CALLBACK_DATA Data,
			_In_    PCFLT_RELATED_OBJECTS FltObjects,
			_Flt_CompletionContext_Outptr_ PVOID* CompletionContext
		);

	FLT_POSTOP_CALLBACK_STATUS
		MiniPostSetInfo(
			_Inout_ PFLT_CALLBACK_DATA Data,
			_In_    PCFLT_RELATED_OBJECTS FltObjects,
			_In_opt_ PVOID CompletionContext,
			_In_    FLT_POST_OPERATION_FLAGS Flags
		);

	// ==== 通信ポート ====
	NTSTATUS
		OnConnect(
			_In_  PFLT_PORT ClientPort,
			_In_opt_ PVOID ServerPortCookie,
			_In_reads_bytes_opt_(SizeOfContext) PVOID ConnectionContext,
			_In_  ULONG SizeOfContext,
			_Outptr_result_maybenull_ PVOID* ConnectionCookie
		);

	VOID
		OnDisconnect(
			_In_opt_ PVOID ConnectionCookie
		);

	NTSTATUS
		OnMessage(
			_In_opt_ PVOID PortCookie,
			_In_reads_bytes_opt_(InputBufferSize) PVOID InputBuffer,
			_In_  ULONG InputBufferSize,
			_Out_writes_bytes_to_opt_(OutputBufferSize, *ReturnOutputBufferLength) PVOID OutputBuffer,
			_In_  ULONG OutputBufferSize,
			_Out_ PULONG ReturnOutputBufferLength
		);

#ifdef __cplusplus
} // extern "C"
#endif
