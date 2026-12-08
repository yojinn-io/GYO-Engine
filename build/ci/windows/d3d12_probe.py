#!/usr/bin/env python3
"""Experiment only (v8-arch-gyo2-windows-warp-ci): what a Windows runner offers Direct3D 12.

Prints the DXGI adapters in EnumAdapters1 order and in EnumAdapterByGpuPreference(HIGH_PERFORMANCE) order (the call
SDL 3.4 makes, SDL_gpu_d3d12.c:8938-8942, index 0), whether D3D12GetDebugInterface succeeds (the debug layer,
d3d12SDKLayers.dll, is installed), and whether a device made with the layer on adapter 0 answers ID3D12InfoQueue1
(the interface SDL's own "D3D12 ERROR" log needs, SDL_gpu_d3d12.c:8790-8811). Judges nothing; always exits 0.
"""
import ctypes
import ctypes.wintypes as w
import sys
import uuid


class GUID(ctypes.Structure):
    _fields_ = [("Data1", w.DWORD), ("Data2", w.WORD), ("Data3", w.WORD), ("Data4", ctypes.c_ubyte * 8)]


def guid(text):
    value = uuid.UUID(text)
    made = GUID(value.fields[0], value.fields[1], value.fields[2])
    made.Data4[:] = list(value.bytes[8:])
    return made


class LUID(ctypes.Structure):
    _fields_ = [("LowPart", w.DWORD), ("HighPart", w.LONG)]


class DXGI_ADAPTER_DESC1(ctypes.Structure):
    _fields_ = [("Description", ctypes.c_wchar * 128), ("VendorId", w.UINT), ("DeviceId", w.UINT),
                ("SubSysId", w.UINT), ("Revision", w.UINT), ("DedicatedVideoMemory", ctypes.c_size_t),
                ("DedicatedSystemMemory", ctypes.c_size_t), ("SharedSystemMemory", ctypes.c_size_t),
                ("AdapterLuid", LUID), ("Flags", w.UINT)]


IID_IDXGIFactory1 = guid("770aae78-f26f-4dba-a829-253c83d1b387")
IID_IDXGIFactory6 = guid("c1b6694f-ff09-44a9-b03c-77900a0a1d17")
IID_IDXGIAdapter1 = guid("29038f61-3839-4626-91fd-086879011a05")
IID_ID3D12Debug = guid("344488b7-6846-474b-b989-f027448245e0")
IID_ID3D12Device = guid("189819f1-1db6-4b57-be54-1821339b85f7")
IID_ID3D12InfoQueue = guid("0742a90b-c387-483f-b946-30a7e4e61458")
IID_ID3D12InfoQueue1 = guid("2852dd88-b484-4c0c-b6b1-67168500e600")
HRESULT = ctypes.c_long


def method(obj, index, *argtypes):
    table = ctypes.cast(obj, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents
    return ctypes.WINFUNCTYPE(HRESULT, ctypes.c_void_p, *argtypes)(table[index])


def release(obj):
    if obj:
        ctypes.WINFUNCTYPE(w.ULONG, ctypes.c_void_p)(
            ctypes.cast(obj, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents[2])(obj)


def query(obj, iid):
    out = ctypes.c_void_p()
    result = method(obj, 0, ctypes.POINTER(GUID), ctypes.POINTER(ctypes.c_void_p))(obj, ctypes.byref(iid), ctypes.byref(out))
    return result, out


def describe(adapter):
    desc = DXGI_ADAPTER_DESC1()
    method(adapter, 10, ctypes.POINTER(DXGI_ADAPTER_DESC1))(adapter, ctypes.byref(desc))  # IDXGIAdapter1::GetDesc1
    return (f"{desc.Description!r} vendor 0x{desc.VendorId:04x} device 0x{desc.DeviceId:04x} "
            f"flags 0x{desc.Flags:x}{' (software)' if desc.Flags & 2 else ''} "
            f"dedicated video {desc.DedicatedVideoMemory >> 20} MiB")


def main():
    print(f"Windows {sys.getwindowsversion()}")
    dxgi = ctypes.WinDLL("dxgi")
    factory = ctypes.c_void_p()
    result = dxgi.CreateDXGIFactory1(ctypes.byref(IID_IDXGIFactory1), ctypes.byref(factory))
    print(f"CreateDXGIFactory1: 0x{result & 0xffffffff:08x}")
    if result < 0:
        return
    print("EnumAdapters1:")
    index = 0
    while True:
        adapter = ctypes.c_void_p()
        result = method(factory, 12, w.UINT, ctypes.POINTER(ctypes.c_void_p))(factory, index, ctypes.byref(adapter))
        if result < 0:
            print(f"  end at {index}: 0x{result & 0xffffffff:08x}")
            break
        print(f"  [{index}] {describe(adapter)}")
        release(adapter)
        index += 1
    result, factory6 = query(factory, IID_IDXGIFactory6)
    first = ctypes.c_void_p()
    if result >= 0:
        print("EnumAdapterByGpuPreference(HIGH_PERFORMANCE):")
        index = 0
        while True:
            adapter = ctypes.c_void_p()
            result = method(factory6, 29, w.UINT, ctypes.c_int, ctypes.POINTER(GUID), ctypes.POINTER(ctypes.c_void_p))(
                factory6, index, 1, ctypes.byref(IID_IDXGIAdapter1), ctypes.byref(adapter))
            if result < 0:
                print(f"  end at {index}: 0x{result & 0xffffffff:08x}")
                break
            print(f"  [{index}] {describe(adapter)}")
            if index == 0:
                first = adapter
            else:
                release(adapter)
            index += 1
        release(factory6)
    else:
        print(f"no IDXGIFactory6: 0x{result & 0xffffffff:08x}")

    d3d12 = ctypes.WinDLL("d3d12")
    debug = ctypes.c_void_p()
    result = d3d12.D3D12GetDebugInterface(ctypes.byref(IID_ID3D12Debug), ctypes.byref(debug))
    print(f"D3D12GetDebugInterface: 0x{result & 0xffffffff:08x} ({'layer present' if result >= 0 else 'no layer'})")
    if result >= 0:
        ctypes.WINFUNCTYPE(None, ctypes.c_void_p)(
            ctypes.cast(debug, ctypes.POINTER(ctypes.POINTER(ctypes.c_void_p))).contents[3])(debug)  # EnableDebugLayer
    device = ctypes.c_void_p()
    d3d12.D3D12CreateDevice.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.POINTER(GUID), ctypes.POINTER(ctypes.c_void_p)]
    result = d3d12.D3D12CreateDevice(first, 0xB000, ctypes.byref(IID_ID3D12Device), ctypes.byref(device))
    print(f"D3D12CreateDevice(adapter 0, 11_0): 0x{result & 0xffffffff:08x}")
    if result >= 0:
        for name, iid in (("ID3D12InfoQueue", IID_ID3D12InfoQueue), ("ID3D12InfoQueue1", IID_ID3D12InfoQueue1)):
            answer, queue = query(device, iid)
            print(f"  QueryInterface({name}): 0x{answer & 0xffffffff:08x}")
            release(queue)
        release(device)
    release(first)
    release(debug)
    release(factory)


if __name__ == "__main__":
    main()
