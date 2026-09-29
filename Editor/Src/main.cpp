#include "EditorApp.h"
#include "WireFrame/Core/Log.h"

#include <cstring>

#if defined(_WIN32)
#include <cstdio>
#include <Windows.h>
#include <DbgHelp.h>
#pragma comment(lib, "dbghelp.lib")

namespace {
LONG WINAPI CrashHandler(EXCEPTION_POINTERS* info) {
    FILE* f = nullptr;
    fopen_s(&f, "crash.txt", "w");
    if (f) {
        fprintf(f, "Unhandled exception 0x%08X at 0x%p\n",
            info->ExceptionRecord->ExceptionCode, info->ExceptionRecord->ExceptionAddress);

        HANDLE process = GetCurrentProcess();
        SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
        SymInitialize(process, nullptr, TRUE);

        STACKFRAME64 frame{};
        CONTEXT* ctx = info->ContextRecord;
#if defined(_M_X64)
        DWORD machineType = IMAGE_FILE_MACHINE_AMD64;
        frame.AddrPC.Offset = ctx->Rip;
        frame.AddrPC.Mode = AddrModeFlat;
        frame.AddrFrame.Offset = ctx->Rbp;
        frame.AddrFrame.Mode = AddrModeFlat;
        frame.AddrStack.Offset = ctx->Rsp;
        frame.AddrStack.Mode = AddrModeFlat;
#endif
        for (int i = 0; i < 64; ++i) {
            if (!StackWalk64(machineType, process, GetCurrentThread(), &frame, ctx,
                              nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) {
                break;
            }
            if (frame.AddrPC.Offset == 0) break;

            char symbolBuffer[sizeof(SYMBOL_INFO) + 256]{};
            SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(symbolBuffer);
            symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            symbol->MaxNameLen = 255;

            DWORD64 displacement = 0;
            DWORD lineDisplacement = 0;
            IMAGEHLP_LINE64 line{};
            line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

            if (SymFromAddr(process, frame.AddrPC.Offset, &displacement, symbol)) {
                if (SymGetLineFromAddr64(process, frame.AddrPC.Offset, &lineDisplacement, &line)) {
                    fprintf(f, "  #%d %s (%s:%lu)\n", i, symbol->Name, line.FileName, line.LineNumber);
                } else {
                    fprintf(f, "  #%d %s\n", i, symbol->Name);
                }
            } else {
                fprintf(f, "  #%d 0x%p\n", i, reinterpret_cast<void*>(frame.AddrPC.Offset));
            }
        }
        fclose(f);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
}
#endif

int main(int argc, char** argv) {
#if defined(_WIN32)
    SetUnhandledExceptionFilter(CrashHandler);
#endif
    WireFrame::Log::Init();

    // D3D12 by default where it exists; Vulkan (MoltenVK on macOS) everywhere else.
#if defined(WIREFRAME_ENABLE_D3D12)
    WireFrame::GraphicsAPI api = WireFrame::GraphicsAPI::D3D12;
#else
    WireFrame::GraphicsAPI api = WireFrame::GraphicsAPI::Vulkan;
#endif
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--vulkan") == 0) {
            api = WireFrame::GraphicsAPI::Vulkan;
        } else if (std::strcmp(argv[i], "--d3d12") == 0) {
            api = WireFrame::GraphicsAPI::D3D12;
        }
    }

    EditorApp app(api);
    app.Run();
    return 0;
}
