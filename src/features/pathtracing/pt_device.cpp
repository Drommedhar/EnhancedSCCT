#include "stdafx.h"
#include "common.hpp"
#include "pt_device.hpp"
#include "pt_backend_internal.hpp"
#include "pt_hdr_output.hpp"

#include <dxgi1_4.h>

// splintercell3.exe imports d3d9.dll!Direct3DCreate9 and calls it once from UD3DRenderDevice init, after PreInit.
// The import is redirected; the D3D12 device is created inside the hook rather than in Install, which runs under
// the loader lock. d3d12.dll, dxgi.dll and Direct3DCreate9On12 are resolved at run time so the ASI still loads on
// Windows 7 and on GPUs without DXR.

namespace
{
    using Direct3DCreate9_t   = IDirect3D9* (WINAPI*)(UINT);
    using Direct3DCreate9Ex_t = HRESULT (WINAPI*)(UINT, IDirect3D9Ex**);
    using CreateDXGIFactory1_t = HRESULT (WINAPI*)(REFIID, void**);
    using CreateDevice_t  = HRESULT (STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
    using CreateTexture_t = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**, HANDLE*);

    using CreateVertexBuffer_t = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, DWORD, DWORD, D3DPOOL, IDirect3DVertexBuffer9**, HANDLE*);
    using CreateIndexBuffer_t = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DIndexBuffer9**, HANDLE*);
    using CreateCubeTexture_t = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DCubeTexture9**, HANDLE*);
    using CreateVolumeTexture_t = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DVolumeTexture9**, HANDLE*);
    using DrawPrimitive_t = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
    using DrawIndexedPrimitive_t = HRESULT (STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
    DrawPrimitive_t realDrawPrimitive = nullptr;
    DrawIndexedPrimitive_t realDrawIndexedPrimitive = nullptr;
    pt::Device::DrawFilter_t drawFilter = nullptr;   // set only while the game's engine draws (pt_capture.cpp)
    constexpr size_t Slot_DrawPrimitive = 81, Slot_DrawIndexedPrimitive = 82;

    HRESULT STDMETHODCALLTYPE DrawPrimitive_Hook(IDirect3DDevice9* self, D3DPRIMITIVETYPE type, UINT start, UINT count)
    {
        if (drawFilter && drawFilter(self))
            return D3D_OK;
        return realDrawPrimitive(self, type, start, count);
    }

    HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive_Hook(IDirect3DDevice9* self, D3DPRIMITIVETYPE type, INT base, UINT minIndex,
        UINT vertices, UINT start, UINT count)
    {
        if (drawFilter && drawFilter(self))
            return D3D_OK;
        return realDrawIndexedPrimitive(self, type, base, minIndex, vertices, start, count);
    }

    CreateVertexBuffer_t realCreateVertices = nullptr;
    CreateIndexBuffer_t realCreateIndices = nullptr;
    CreateCubeTexture_t realCreateCubeTexture = nullptr;
    CreateVolumeTexture_t realCreateVolumeTexture = nullptr;

    // IDirect3D9 and IDirect3DDevice9 vtable slots
    constexpr size_t Slot_CreateDevice        = 16;
    constexpr size_t Slot_CreateTexture       = 23;
    constexpr size_t Slot_CreateVolumeTexture = 24;
    constexpr size_t Slot_CreateCubeTexture   = 25;

    Direct3DCreate9_t realCreate9 = nullptr;
    CreateDevice_t    realCreateDevice = nullptr;
    CreateTexture_t   realCreateTexture = nullptr;

    bool                d3d12Tried = false;
    bool                using9On12Ex = false;
    ID3D12Device5*      device12 = nullptr;
    ID3D12CommandQueue* queue = nullptr;
    PFN_Direct3DCreate9On12 GetCreate9On12()
    {
        auto d3d9 = GetModuleHandleW(L"d3d9.dll");
        return d3d9 ? reinterpret_cast<PFN_Direct3DCreate9On12>(GetProcAddress(d3d9, "Direct3DCreate9On12")) : nullptr;
    }
    PFN_Direct3DCreate9On12Ex GetCreate9On12Ex()
    {
        auto d3d9 = GetModuleHandleW(L"d3d9.dll");
        return d3d9 ? reinterpret_cast<PFN_Direct3DCreate9On12Ex>(GetProcAddress(d3d9, "Direct3DCreate9On12Ex")) : nullptr;
    }
    std::vector<IDirect3D9*> on12Factories;
    bool active = false;

    template <typename T>
    void Drop(T*& object)
    {
        if (object)
            object->Release();
        object = nullptr;
    }

    template <typename Fn>
    bool PatchVtable(void* object, size_t slot, void* detour, Fn& original)
    {
        void** vtable = *static_cast<void***>(object);
        if (vtable[slot] == detour)
            return true;

        DWORD oldProtect;
        if (!VirtualProtect(&vtable[slot], sizeof(void*), PAGE_READWRITE, &oldProtect))
            return false;
        original = reinterpret_cast<Fn>(vtable[slot]);
        vtable[slot] = detour;
        VirtualProtect(&vtable[slot], sizeof(void*), oldProtect, &oldProtect);
        return true;
    }

    // D3D9 adapter 0 is the one driving the primary display; its LUID picks the same GPU in DXGI
    bool DefaultAdapterLuid(LUID& luid)
    {
        auto d3d9 = GetModuleHandleW(L"d3d9.dll");
        auto create9Ex = d3d9 ? reinterpret_cast<Direct3DCreate9Ex_t>(GetProcAddress(d3d9, "Direct3DCreate9Ex")) : nullptr;
        IDirect3D9Ex* d3d = nullptr;
        if (!create9Ex || FAILED(create9Ex(D3D_SDK_VERSION, &d3d)) || !d3d)
            return false;

        const bool ok = SUCCEEDED(d3d->GetAdapterLUID(D3DADAPTER_DEFAULT, &luid));
        d3d->Release();
        return ok;
    }

    IDXGIAdapter1* FindAdapter()
    {
        static const auto dxgi = LoadLibraryW(L"dxgi.dll");
        auto createFactory = dxgi ? reinterpret_cast<CreateDXGIFactory1_t>(GetProcAddress(dxgi, "CreateDXGIFactory1")) : nullptr;
        IDXGIFactory1* factory = nullptr;
        if (!createFactory || FAILED(createFactory(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))))
            return nullptr;

        LUID luid{};
        const bool haveLuid = DefaultAdapterLuid(luid);

        IDXGIAdapter1* chosen = nullptr;
        IDXGIAdapter1* adapter = nullptr;
        for (UINT i = 0; SUCCEEDED(factory->EnumAdapters1(i, &adapter)); i++)
        {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            const bool match = haveLuid
                ? desc.AdapterLuid.LowPart == luid.LowPart && desc.AdapterLuid.HighPart == luid.HighPart
                : i == 0;
            if (match && !chosen)
                chosen = adapter;
            else
                adapter->Release();
        }
        factory->Release();
        return chosen;
    }

    bool ShaderModel65(ID3D12Device5* device)
    {
        D3D12_FEATURE_DATA_SHADER_MODEL model{ D3D_SHADER_MODEL_6_5 };
        return SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &model, sizeof(model))) &&
            model.HighestShaderModel >= D3D_SHADER_MODEL_6_5;
    }

    bool CreateCompatibleDevice(ID3D12Device5*& device)
    {
        static const auto d3d12 = LoadLibraryW(L"d3d12.dll");
        auto createDevice = d3d12 ? reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(GetProcAddress(d3d12, "D3D12CreateDevice")) : nullptr;
        if (!createDevice || !GetCreate9On12())
        {
            spdlog::info("PathTracing: d3d12.dll or Direct3DCreate9On12 not available, native D3D9");
            return false;
        }

        IDXGIAdapter1* adapter = FindAdapter();
        DXGI_ADAPTER_DESC1 desc{};
        if (adapter)
            adapter->GetDesc1(&desc);

        const HRESULT hr = createDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device5), reinterpret_cast<void**>(&device));
        Drop(adapter);
        if (FAILED(hr))
        {
            spdlog::info("PathTracing: no ID3D12Device5 on the default adapter ({:08X}), native D3D9", static_cast<uint32_t>(hr));
            return false;
        }

        D3D12_FEATURE_DATA_D3D12_OPTIONS5 options5{};
        D3D12_FEATURE_DATA_D3D12_OPTIONS options{};
        const bool dxr11 = SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &options5, sizeof(options5))) &&
            options5.RaytracingTier >= D3D12_RAYTRACING_TIER_1_1;
        const bool binding = SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &options, sizeof(options))) &&
            options.ResourceBindingTier >= D3D12_RESOURCE_BINDING_TIER_2 && options.TypedUAVLoadAdditionalFormats;
        const bool sm65 = ShaderModel65(device);

        char name[128] = {};
        WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, sizeof(name) - 1, nullptr, nullptr);
        spdlog::info("PathTracing: D3D12 on {}, raytracing tier {:#x}, SM 6.5 {}, binding tier {}, typed UAV loads {}",
            name, static_cast<int>(options5.RaytracingTier), sm65,
            static_cast<int>(options.ResourceBindingTier), !!options.TypedUAVLoadAdditionalFormats);

        if (!dxr11 || !sm65 || !binding)
        {
            spdlog::info("PathTracing: GPU lacks DXR 1.1 / SM 6.5 / binding tier 2, native D3D9");
            Drop(device);
            return false;
        }

        return true;
    }

    bool CreateD3D12()
    {
        if (!CreateCompatibleDevice(device12))
            return false;

        D3D12_COMMAND_QUEUE_DESC queueDesc{};
        queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
        if (FAILED(device12->CreateCommandQueue(&queueDesc, __uuidof(ID3D12CommandQueue), reinterpret_cast<void**>(&queue))))
        {
            spdlog::error("PathTracing: command queue creation failed, native D3D9");
            Drop(device12);
            return false;
        }
        return true;
    }

    HRESULT STDMETHODCALLTYPE CreateTexture_Hook(IDirect3DDevice9* self, UINT width, UINT height, UINT levels, DWORD usage,
        D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9** texture, HANDLE* shared)
    {
        if (using9On12Ex && pool == D3DPOOL_MANAGED)
        {
            pool = D3DPOOL_DEFAULT;
            usage |= D3DUSAGE_DYNAMIC;
        }
        const HRESULT hr = realCreateTexture(self, width, height, levels, usage, format, pool, texture, shared);
        // A new texture may reuse the address of one the backend copied
        if (SUCCEEDED(hr) && texture && *texture)
            pt::bk::ForgetTexture(*texture);
        return hr;
    }

    HRESULT STDMETHODCALLTYPE CreateCubeTexture_Hook(IDirect3DDevice9* self, UINT edgeLength, UINT levels, DWORD usage,
        D3DFORMAT format, D3DPOOL pool, IDirect3DCubeTexture9** texture, HANDLE* shared)
    {
        if (using9On12Ex && pool == D3DPOOL_MANAGED)
        {
            pool = D3DPOOL_DEFAULT;
            usage |= D3DUSAGE_DYNAMIC;
        }
        return realCreateCubeTexture(self, edgeLength, levels, usage, format, pool, texture, shared);
    }

    HRESULT STDMETHODCALLTYPE CreateVolumeTexture_Hook(IDirect3DDevice9* self, UINT width, UINT height, UINT depth, UINT levels,
        DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DVolumeTexture9** texture, HANDLE* shared)
    {
        if (using9On12Ex && pool == D3DPOOL_MANAGED)
        {
            pool = D3DPOOL_DEFAULT;
            usage |= D3DUSAGE_DYNAMIC;
        }
        return realCreateVolumeTexture(self, width, height, depth, levels, usage, format, pool, texture, shared);
    }

    template<typename Create>
    HRESULT CreateReadableGeometry(IDirect3DDevice9* device, DWORD usage, D3DPOOL pool, Create create)
    {
        if (using9On12Ex && pool == D3DPOOL_MANAGED)
            pool = D3DPOOL_DEFAULT;
        if (pool == D3DPOOL_DEFAULT && (usage & D3DUSAGE_WRITEONLY))
        {
            IDirect3DDevice9On12* on12 = nullptr;
            if (SUCCEEDED(device->QueryInterface(__uuidof(IDirect3DDevice9On12), reinterpret_cast<void**>(&on12))))
            {
                on12->Release();
                const HRESULT hr = create(usage & ~D3DUSAGE_WRITEONLY, pool);
                if (SUCCEEDED(hr))
                    return hr;
            }
        }
        return create(usage, pool);
    }

    HRESULT STDMETHODCALLTYPE CreateVertices(IDirect3DDevice9* self, UINT bytes, DWORD usage, DWORD fvf, D3DPOOL pool,
        IDirect3DVertexBuffer9** result, HANDLE* shared)
    {
        return CreateReadableGeometry(self, usage, pool, [&](DWORD flags, D3DPOOL actualPool) {
            return realCreateVertices(self, bytes, flags, fvf, actualPool, result, shared);
        });
    }

    HRESULT STDMETHODCALLTYPE CreateIndices(IDirect3DDevice9* self, UINT bytes, DWORD usage, D3DFORMAT format, D3DPOOL pool,
        IDirect3DIndexBuffer9** result, HANDLE* shared)
    {
        return CreateReadableGeometry(self, usage, pool, [&](DWORD flags, D3DPOOL actualPool) {
            return realCreateIndices(self, bytes, flags, format, actualPool, result, shared);
        });
    }

    // Each vision filter mesh has 64 x 64 packed DWORD vertices. The game's fill loop writes
    // all 16 KiB, but its Lock call specifies the vertex count in bytes. D3D9On12 uploads only
    // the locked quarter, leaving most of the fullscreen filter mesh undefined.
    void FixVisionGridUpload()
    {
        auto lock = hook::pattern("55 8D 4C 24 14 51 68 00 10 00 00 55 50 89 6C 24 24 FF 52 2C 8B 74 24 10");
        if (lock.size() != 1)
        {
            spdlog::warn("VisionGridUpload: vertex buffer lock pattern not found");
            return;
        }

        constexpr uint32_t gridBytes = 64 * 64 * sizeof(DWORD);
        injector::WriteMemory<uint32_t>(lock.get_first(7), gridBytes, true);
        spdlog::info("VisionGridUpload: locking all {} bytes of the vision filter meshes", gridBytes);
    }

    HRESULT STDMETHODCALLTYPE CreateDevice_Hook(IDirect3D9* self, UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags,
        D3DPRESENT_PARAMETERS* parameters, IDirect3DDevice9** result)
    {
        const bool on12Factory = std::find(on12Factories.begin(), on12Factories.end(), self) != on12Factories.end();
        // The raster albedo pass saves and restores shader constants, which a pure device cannot report
        if (on12Factory)
            flags &= ~D3DCREATE_PUREDEVICE;
        const HRESULT hr = realCreateDevice(self, adapter, type, window, flags, parameters, result);
        if (FAILED(hr) || !result || !*result || !on12Factory)
            return hr;

        IDirect3DDevice9On12* on12 = nullptr;
        if (FAILED((*result)->QueryInterface(__uuidof(IDirect3DDevice9On12), reinterpret_cast<void**>(&on12))) || !on12)
        {
            spdlog::error("PathTracing: the device has no IDirect3DDevice9On12, tracing unavailable");
            return hr;
        }
        on12->Release();

        if (!PatchVtable(*result, Slot_CreateTexture, reinterpret_cast<void*>(&CreateTexture_Hook), realCreateTexture))
            spdlog::warn("PathTracing: CreateTexture hook failed, texture cache cannot see reused pointers");
        if (using9On12Ex)
        {
            PatchVtable(*result, Slot_CreateVolumeTexture, reinterpret_cast<void*>(&CreateVolumeTexture_Hook), realCreateVolumeTexture);
            PatchVtable(*result, Slot_CreateCubeTexture, reinterpret_cast<void*>(&CreateCubeTexture_Hook), realCreateCubeTexture);
        }

        if (!PatchVtable(*result, 26, reinterpret_cast<void*>(&CreateVertices), realCreateVertices))
            spdlog::warn("PathTracing: default-pool vertex buffers may be unreadable");
        if (!PatchVtable(*result, 27, reinterpret_cast<void*>(&CreateIndices), realCreateIndices))
            spdlog::warn("PathTracing: default-pool index buffers may be unreadable");

        if (!PatchVtable(*result, Slot_DrawPrimitive, reinterpret_cast<void*>(&DrawPrimitive_Hook), realDrawPrimitive) ||
            !PatchVtable(*result, Slot_DrawIndexedPrimitive, reinterpret_cast<void*>(&DrawIndexedPrimitive_Hook), realDrawIndexedPrimitive))
            spdlog::warn("PathTracing: draw hooks failed, the game's unneeded draws still run");

        if (!active)
            FixVisionGridUpload();
        pt::bk::SelfTestInstall(*result);
        pt::Hdr::Install(*result);
        active = true;
        // Compile D3D12 pipelines and allocate arenas while 32-bit VA space is plentiful
        pt::Backend::Ready();
        spdlog::info("PathTracing: D3D9 device created on D3D12 (9On12), adapter {}", adapter);
        return hr;
    }

    IDirect3D9* WINAPI Direct3DCreate9_Hook(UINT sdkVersion)
    {
        if (!d3d12Tried)
        {
            d3d12Tried = true;
            CreateD3D12();
        }
        if (!device12)
            return realCreate9(sdkVersion);

        D3D9ON12_ARGS args{};
        args.Enable9On12 = TRUE;
        args.pD3D12Device = device12;
        args.ppD3D12Queues[0] = queue;
        args.NumQueues = 1;
        IDirect3D9* d3d = GetCreate9On12()(sdkVersion, &args, 1);
        using9On12Ex = false;
        if (d3d)
        {
            D3DCAPS9 caps{};
            if (FAILED(d3d->GetDeviceCaps(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, &caps)))
            {
                d3d->Release();
                d3d = nullptr;
                if (auto createEx = GetCreate9On12Ex())
                {
                    IDirect3D9Ex* d3dEx = nullptr;
                    if (SUCCEEDED(createEx(sdkVersion, &args, 1, &d3dEx)) && d3dEx)
                    {
                        d3d = d3dEx;
                        using9On12Ex = true;
                        spdlog::info("PathTracing: using Direct3DCreate9On12Ex (display standby fallback)");
                    }
                }
            }
        }
        if (!d3d)
        {
            spdlog::error("PathTracing: Direct3DCreate9On12 failed, native D3D9");
            return realCreate9(sdkVersion);
        }

        if (!PatchVtable(d3d, Slot_CreateDevice, reinterpret_cast<void*>(&CreateDevice_Hook), realCreateDevice))
        {
            spdlog::error("PathTracing: CreateDevice hook failed, native D3D9");
            d3d->Release();
            return realCreate9(sdkVersion);
        }

        on12Factories.push_back(d3d);
        return d3d;
    }
}

void pt::Device::Install(bool useDx12)
{
    if (!useDx12)
    {
        spdlog::info("PathTracing: off, native D3D9");
        return;
    }

    HMODULE exe = GetModuleHandleW(nullptr);
    realCreate9 = reinterpret_cast<Direct3DCreate9_t>(Memory::ReadIAT(exe, "d3d9.dll", "Direct3DCreate9"));
    if (!realCreate9 || !Memory::WriteIAT(exe, "d3d9.dll", "Direct3DCreate9", reinterpret_cast<void*>(&Direct3DCreate9_Hook)))
    {
        spdlog::error("PathTracing: Direct3DCreate9 import not found, native D3D9");
        return;
    }
    spdlog::info("PathTracing: Direct3DCreate9 hooked, the device is created on D3D12 if the GPU supports DXR 1.1");
}

bool pt::Device::Active()
{
    return active;
}

bool pt::Device::Supported()
{
    if (active)
        return true;
    static const bool supported = [] {
        ID3D12Device5* probe = nullptr;
        const bool compatible = CreateCompatibleDevice(probe);
        Drop(probe);
        return compatible;
    }();
    return supported;
}

uint32_t pt::Device::VendorId()
{
    static const uint32_t vendor = [] {
        IDXGIAdapter1* adapter = FindAdapter();
        DXGI_ADAPTER_DESC1 desc{};
        if (adapter)
        {
            adapter->GetDesc1(&desc);
            adapter->Release();
        }
        return static_cast<uint32_t>(desc.VendorId);
    }();
    return vendor;
}

void pt::Device::SetDrawFilter(DrawFilter_t filter)
{
    drawFilter = filter;
}

ID3D12Device5* pt::Device::D3D12()
{
    return active ? device12 : nullptr;
}

ID3D12CommandQueue* pt::Device::Queue()
{
    return active ? queue : nullptr;
}
