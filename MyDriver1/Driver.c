#include "Driver.h"

PFLT_FILTER gFilterHandle = NULL;
PFLT_PORT   gServerPort = NULL;
PFLT_PORT   gClientPort = NULL;

/* 登録テーブル */
CONST FLT_OPERATION_REGISTRATION Callbacks[] = {
  { IRP_MJ_CREATE,          0, MiniPreCreate,  MiniPostCreate  },
  { IRP_MJ_WRITE,           0, MiniPreWrite,   MiniPostWrite   },
  { IRP_MJ_SET_INFORMATION, 0, MiniPreSetInfo, MiniPostSetInfo },
  { IRP_MJ_OPERATION_END }
};

const FLT_REGISTRATION FilterRegistration = {
  sizeof(FLT_REGISTRATION),
  FLT_REGISTRATION_VERSION,
  0,
  NULL,
  Callbacks,
  MiniUnload,   /* ← DriverUnload ではなく、前方宣言したミニフィルタ用 Unload を登録 */
  NULL,NULL,NULL,NULL,NULL,NULL,NULL
};

static VOID FillAndSend(ULONG op, PFLT_CALLBACK_DATA Data) {
    if (!gClientPort) return; // 未接続時は捨てる（MVP）
    SC_EVENT ev = { 0 };
    KeQuerySystemTimePrecise(&ev.Timestamp);
    ev.ProcessId = (ULONG)(ULONG_PTR)PsGetCurrentProcessId();
    ev.Operation = op;
    ev.Flags = NT_SUCCESS(Data->IoStatus.Status) ? 0 : 1;

    PFLT_FILE_NAME_INFORMATION ni = NULL;
    if (NT_SUCCESS(FltGetFileNameInformation(Data, FLT_FILE_NAME_NORMALIZED | FLT_FILE_NAME_QUERY_DEFAULT, &ni))) {
        FltParseFileNameInformation(ni);
        size_t len = min((SIZE_T)(ni->Name.Length / sizeof(WCHAR)), (SIZE_T)(SC_PATH_MAX - 1));
        RtlCopyMemory(ev.Path, ni->Name.Buffer, len * sizeof(WCHAR));
        ev.Path[len] = L'\0';
        FltReleaseFileNameInformation(ni);
    }

    LARGE_INTEGER to; to.QuadPart = -10 * 1000 * 1000; // 1s
    ULONG ret = 0;
    FltSendMessage(gFilterHandle, &gClientPort, &ev, sizeof(ev), NULL, &ret, &to);
}

NTSTATUS DriverEntry(PDRIVER_OBJECT DriverObject, PUNICODE_STRING RegistryPath)
{
    UNREFERENCED_PARAMETER(RegistryPath);
    NTSTATUS status = FltRegisterFilter(DriverObject, &FilterRegistration, &gFilterHandle);
    if (!NT_SUCCESS(status)) return status;

    UNICODE_STRING name = RTL_CONSTANT_STRING(SC_PORT_NAME);
    OBJECT_ATTRIBUTES oa; InitializeObjectAttributes(&oa, &name, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE, NULL, NULL);
    status = FltCreateCommunicationPort(gFilterHandle, &gServerPort, &oa, NULL, OnConnect, OnDisconnect, OnMessage, 1);
    if (!NT_SUCCESS(status)) { FltUnregisterFilter(gFilterHandle); return status; }

    return FltStartFiltering(gFilterHandle);
}

/* ===== Unload（ミニフィルタ用 / 型に注意） ===== */
NTSTATUS FLTAPI MiniUnload(_In_ FLT_FILTER_UNLOAD_FLAGS Flags)
{
    UNREFERENCED_PARAMETER(Flags);
    if (gClientPort)  FltCloseClientPort(gFilterHandle, &gClientPort);
    if (gServerPort)  FltCloseCommunicationPort(gServerPort);
    if (gFilterHandle)FltUnregisterFilter(gFilterHandle);
    return STATUS_SUCCESS;
}

/* ===== Pre/Post 実体：Pre は FLT_PREOP_CALLBACK_STATUS を返す ===== */
FLT_PREOP_CALLBACK_STATUS
MiniPreCreate(
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_    PCFLT_RELATED_OBJECTS FltObjects,
    _Flt_CompletionContext_Outptr_ PVOID* CompletionContext
)
{
    UNREFERENCED_PARAMETER(Data);
    UNREFERENCED_PARAMETER(FltObjects);
    UNREFERENCED_PARAMETER(CompletionContext);
    return FLT_PREOP_SUCCESS_WITH_CALLBACK;
}

FLT_POSTOP_CALLBACK_STATUS
MiniPostCreate(
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_    PCFLT_RELATED_OBJECTS FltObjects,
    _In_opt_ PVOID CompletionContext,
    _In_    FLT_POST_OPERATION_FLAGS Flags
)
{
    UNREFERENCED_PARAMETER(FltObjects); 
    UNREFERENCED_PARAMETER(CompletionContext);
    UNREFERENCED_PARAMETER(Flags);
    FillAndSend(1, Data); 
    return FLT_POSTOP_FINISHED_PROCESSING;
}

// Write
FLT_PREOP_CALLBACK_STATUS
MiniPreWrite(
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_    PCFLT_RELATED_OBJECTS FltObjects,
    _Flt_CompletionContext_Outptr_ PVOID* CompletionContext
)
{
    UNREFERENCED_PARAMETER(Data);
    UNREFERENCED_PARAMETER(FltObjects);
    UNREFERENCED_PARAMETER(CompletionContext);
    return FLT_PREOP_SUCCESS_WITH_CALLBACK;
}

FLT_POSTOP_CALLBACK_STATUS
MiniPostWrite(
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_    PCFLT_RELATED_OBJECTS FltObjects,
    _In_opt_ PVOID CompletionContext,
    _In_    FLT_POST_OPERATION_FLAGS Flags
)
{
    UNREFERENCED_PARAMETER(FltObjects);
    UNREFERENCED_PARAMETER(CompletionContext);
    UNREFERENCED_PARAMETER(Flags);
    FillAndSend(2, Data);
    return FLT_POSTOP_FINISHED_PROCESSING;
}

// SetInfo
FLT_PREOP_CALLBACK_STATUS
MiniPreSetInfo(
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_    PCFLT_RELATED_OBJECTS FltObjects,
    _Flt_CompletionContext_Outptr_ PVOID* CompletionContext
)
{
    UNREFERENCED_PARAMETER(Data);
    UNREFERENCED_PARAMETER(FltObjects);
    UNREFERENCED_PARAMETER(CompletionContext);
    return FLT_PREOP_SUCCESS_WITH_CALLBACK;
}

FLT_POSTOP_CALLBACK_STATUS
MiniPostSetInfo(
    _Inout_ PFLT_CALLBACK_DATA Data,
    _In_    PCFLT_RELATED_OBJECTS FltObjects,
    _In_opt_ PVOID CompletionContext,
    _In_    FLT_POST_OPERATION_FLAGS Flags
)
{
    UNREFERENCED_PARAMETER(FltObjects);
    UNREFERENCED_PARAMETER(CompletionContext);
    UNREFERENCED_PARAMETER(Flags);

    FILE_INFORMATION_CLASS fic =
        Data->Iopb->Parameters.SetFileInformation.FileInformationClass;

    if (fic == FileRenameInformation || fic == FileRenameInformationEx)
        FillAndSend(3, Data);
    else if (fic == FileDispositionInformation || fic == FileDispositionInformationEx)
        FillAndSend(4, Data);

    return FLT_POSTOP_FINISHED_PROCESSING;
}

NTSTATUS
OnConnect(
    _In_  PFLT_PORT ClientPort,
    _In_opt_ PVOID ServerPortCookie,
    _In_reads_bytes_opt_(SizeOfContext) PVOID ConnectionContext,
    _In_  ULONG SizeOfContext,
    _Outptr_result_maybenull_ PVOID* ConnectionCookie
)
{
    UNREFERENCED_PARAMETER(ServerPortCookie);
    UNREFERENCED_PARAMETER(ConnectionContext);
    UNREFERENCED_PARAMETER(SizeOfContext);

    gClientPort = ClientPort;

    // 初期化していないと警告が出るので明示的に NULL を返す
    if (ConnectionCookie) {
        *ConnectionCookie = NULL;
    }

    return STATUS_SUCCESS;
}

VOID
OnDisconnect(
    _In_opt_ PVOID ConnectionCookie
)
{
    UNREFERENCED_PARAMETER(ConnectionCookie);

    if (gClientPort) {
        FltCloseClientPort(gFilterHandle, &gClientPort);
        gClientPort = NULL;
    }
}

NTSTATUS
OnMessage(
    _In_opt_ PVOID PortCookie,
    _In_reads_bytes_opt_(InputBufferSize) PVOID InputBuffer,
    _In_  ULONG InputBufferSize,
    _Out_writes_bytes_to_opt_(OutputBufferSize, *ReturnOutputBufferLength) PVOID OutputBuffer,
    _In_  ULONG OutputBufferSize,
    _Out_ PULONG ReturnOutputBufferLength
)
{
    UNREFERENCED_PARAMETER(PortCookie);
    UNREFERENCED_PARAMETER(InputBuffer);
    UNREFERENCED_PARAMETER(InputBufferSize);
    UNREFERENCED_PARAMETER(OutputBuffer);
    UNREFERENCED_PARAMETER(OutputBufferSize);

    if (ReturnOutputBufferLength) {
        *ReturnOutputBufferLength = 0;
    }

    return STATUS_SUCCESS;
}
