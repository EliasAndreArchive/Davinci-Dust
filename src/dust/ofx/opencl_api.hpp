#pragma once

#include <cstddef>
#include <map>
#include <mutex>
#include <utility>
#include <windows.h>

namespace filmGate {

struct BufferLayout {
    int x;
    int y;
    int width;
    int height;
    int pitch;
};

class OpenClApi {
    HMODULE library = LoadLibraryExW(L"OpenCL.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);

    template<typename Function>
    Function resolve(const char* name) const {
        return library ? reinterpret_cast<Function>(GetProcAddress(library, name)) : nullptr;
    }

public:
    using Context = struct _cl_context*;
    using Device = struct _cl_device_id*;
    using Queue = struct _cl_command_queue*;
    using Program = struct _cl_program*;
    using Kernel = struct _cl_kernel*;
    using Buffer = struct _cl_mem*;
    using Event = struct _cl_event*;

    static constexpr unsigned QueueContext = 0x1090u;
    static constexpr unsigned QueueDevice = 0x1091u;

    static const OpenClApi& get() {
        static const OpenClApi api;
        return api;
    }

    using QueueInfo = int(WINAPI*)(Queue, unsigned, size_t, void*, size_t*);
    using CreateProgram = Program(WINAPI*)(Context, unsigned, const char**, const size_t*, int*);
    using BuildProgram = int(WINAPI*)(Program, unsigned, const Device*, const char*, void(WINAPI*)(Program, void*), void*);
    QueueInfo const queueInfo = resolve<QueueInfo>("clGetCommandQueueInfo");
    CreateProgram const createProgram = resolve<CreateProgram>("clCreateProgramWithSource");
    BuildProgram const buildProgram = resolve<BuildProgram>("clBuildProgram");
    int (WINAPI* const releaseProgram)(Program) = resolve<int(WINAPI*)(Program)>("clReleaseProgram");
    Kernel (WINAPI* const createKernel)(Program, const char*, int*) =
        resolve<Kernel(WINAPI*)(Program, const char*, int*)>("clCreateKernel");
    int (WINAPI* const releaseKernel)(Kernel) = resolve<int(WINAPI*)(Kernel)>("clReleaseKernel");
    int (WINAPI* const setArgument)(Kernel, unsigned, size_t, const void*) =
        resolve<int(WINAPI*)(Kernel, unsigned, size_t, const void*)>("clSetKernelArg");
    using Enqueue = int(WINAPI*)(Queue, Kernel, unsigned, const size_t*, const size_t*, const size_t*,
                                 unsigned, const Event*, Event*);
    Enqueue const enqueue = resolve<Enqueue>("clEnqueueNDRangeKernel");


    using CreateBuffer = Buffer(WINAPI*)(Context, unsigned long long, size_t, void*, int*);
    CreateBuffer const createBuffer = resolve<CreateBuffer>("clCreateBuffer");
    int (WINAPI* const releaseBuffer)(Buffer) = resolve<int(WINAPI*)(Buffer)>("clReleaseMemObject");

    bool available() const {
        return queueInfo && createProgram && buildProgram && releaseProgram && createKernel &&
               releaseKernel && setArgument && enqueue && createBuffer && releaseBuffer;
    }
};

}  // namespace filmGate
