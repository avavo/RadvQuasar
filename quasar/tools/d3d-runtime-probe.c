/* Copyright 2026 Quasar. SPDX-License-Identifier: MIT */
#define COBJMACROS
#define WIDL_C_INLINE_WRAPPERS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <d3d12.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

enum { WIDTH = 64, HEIGHT = 64, WORKERS = 4, ITERATIONS = 65536 };
static volatile LONG total;
static const float clear_color[4] = {0.25f, 0.5f, 0.75f, 1.0f};

static LRESULT CALLBACK probe_window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
   return DefWindowProcA(window, message, wparam, lparam);
}

static int failed(const char *where, HRESULT hr)
{
   printf("FAIL operation=%s hr=0x%08lx\n", where, (unsigned long)hr);
   return 1;
}

static int pixels(const uint8_t *data, size_t stride)
{
   const int expected[4] = {64, 128, 191, 255};
   unsigned errors = 0;
   for (unsigned y = 0; y < HEIGHT; y++)
      for (unsigned x = 0; x < WIDTH; x++)
         for (unsigned c = 0; c < 4; c++) {
            int delta = data[y * stride + x * 4 + c] - expected[c];
            errors += delta < -1 || delta > 1;
         }
   printf("pixel_values=%u mismatches=%u\n", WIDTH * HEIGHT * 4, errors);
   return errors != 0;
}

static DWORD WINAPI worker(void *parameter)
{
   uintptr_t index = (uintptr_t)parameter;
   uint32_t state = (uint32_t)index + 1;
   for (unsigned i = 0; i < ITERATIONS; i++) {
      state = state * 1664525u + 1013904223u;
      InterlockedIncrement(&total);
   }
   return state;
}

static int cpu(void)
{
   HANDLE threads[WORKERS];
   for (uintptr_t i = 0; i < WORKERS; i++) {
      threads[i] = CreateThread(NULL, 0, worker, (void *)i, 0, NULL);
      if (!threads[i]) return failed("CreateThread", HRESULT_FROM_WIN32(GetLastError()));
   }
   DWORD result = WaitForMultipleObjects(WORKERS, threads, TRUE, 15000);
   if (result != WAIT_OBJECT_0) return failed("WaitForMultipleObjects", E_FAIL);
   for (unsigned i = 0; i < WORKERS; i++) {
      uint32_t expected = i + 1;
      for (unsigned j = 0; j < ITERATIONS; j++) expected = expected * 1664525u + 1013904223u;
      DWORD observed = 0;
      if (!GetExitCodeThread(threads[i], &observed) || observed != expected)
         return failed("translated_integer_result", E_FAIL);
      CloseHandle(threads[i]);
   }
   printf("atomic_total=%ld expected=%u\n", total, WORKERS * ITERATIONS);
   return total != WORKERS * ITERATIONS;
}

static int dx11(void)
{
   ID3D11Device *device = NULL;
   ID3D11DeviceContext *context = NULL;
   D3D_FEATURE_LEVEL level;
   HRESULT hr = D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0,
                                 D3D11_SDK_VERSION, &device, &level, &context);
   if (FAILED(hr)) return failed("D3D11CreateDevice", hr);
   printf("dx11_feature_level=0x%x\n", level);
   D3D11_TEXTURE2D_DESC desc = {0};
   desc.Width = WIDTH; desc.Height = HEIGHT; desc.MipLevels = 1; desc.ArraySize = 1;
   desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; desc.SampleDesc.Count = 1;
   desc.Usage = D3D11_USAGE_DEFAULT; desc.BindFlags = D3D11_BIND_RENDER_TARGET;
   ID3D11Texture2D *image = NULL, *readback = NULL;
   ID3D11RenderTargetView *rtv = NULL;
   hr = ID3D11Device_CreateTexture2D(device, &desc, NULL, &image);
   if (FAILED(hr)) return failed("DX11 texture", hr);
   hr = ID3D11Device_CreateRenderTargetView(device, (ID3D11Resource *)image, NULL, &rtv);
   if (FAILED(hr)) return failed("DX11 RTV", hr);
   desc.Usage = D3D11_USAGE_STAGING; desc.BindFlags = 0; desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
   hr = ID3D11Device_CreateTexture2D(device, &desc, NULL, &readback);
   if (FAILED(hr)) return failed("DX11 readback", hr);
   ID3D11DeviceContext_ClearRenderTargetView(context, rtv, clear_color);
   ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)readback, (ID3D11Resource *)image);
   D3D11_MAPPED_SUBRESOURCE map;
   hr = ID3D11DeviceContext_Map(context, (ID3D11Resource *)readback, 0, D3D11_MAP_READ, 0, &map);
   if (FAILED(hr)) return failed("DX11 Map", hr);
   int result = pixels(map.pData, map.RowPitch);
   ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)readback, 0);
   ID3D11RenderTargetView_Release(rtv); ID3D11Texture2D_Release(image); ID3D11Texture2D_Release(readback);
   ID3D11DeviceContext_Release(context); ID3D11Device_Release(device);
   return result;
}

static int dx12(void)
{
   ID3D12Device *device = NULL;
   HRESULT hr = D3D12CreateDevice(NULL, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&device);
   if (FAILED(hr)) return failed("D3D12CreateDevice", hr);
   D3D12_COMMAND_QUEUE_DESC qdesc = {0};
   ID3D12CommandQueue *queue = NULL;
   hr = ID3D12Device_CreateCommandQueue(device, &qdesc, &IID_ID3D12CommandQueue, (void **)&queue);
   if (FAILED(hr)) return failed("DX12 queue", hr);
   ID3D12CommandAllocator *allocator = NULL;
   hr = ID3D12Device_CreateCommandAllocator(device, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                           &IID_ID3D12CommandAllocator, (void **)&allocator);
   if (FAILED(hr)) return failed("DX12 allocator", hr);
   ID3D12GraphicsCommandList *list = NULL;
   hr = ID3D12Device_CreateCommandList(device, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator, NULL,
                                     &IID_ID3D12GraphicsCommandList, (void **)&list);
   if (FAILED(hr)) return failed("DX12 list", hr);
   D3D12_HEAP_PROPERTIES heap = {0}; heap.Type = D3D12_HEAP_TYPE_DEFAULT;
   D3D12_RESOURCE_DESC desc = {0};
   desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D; desc.Width = WIDTH; desc.Height = HEIGHT;
   desc.DepthOrArraySize = 1; desc.MipLevels = 1; desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
   desc.SampleDesc.Count = 1; desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
   ID3D12Resource *image = NULL, *readback = NULL;
   hr = ID3D12Device_CreateCommittedResource(device, &heap, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_RENDER_TARGET, NULL, &IID_ID3D12Resource, (void **)&image);
   if (FAILED(hr)) return failed("DX12 texture", hr);
   heap.Type = D3D12_HEAP_TYPE_READBACK;
   desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; desc.Width = WIDTH * HEIGHT * 4;
   desc.Height = 1; desc.Format = DXGI_FORMAT_UNKNOWN; desc.Flags = 0; desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
   hr = ID3D12Device_CreateCommittedResource(device, &heap, D3D12_HEAP_FLAG_NONE, &desc,
        D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource, (void **)&readback);
   if (FAILED(hr)) return failed("DX12 readback", hr);
   D3D12_DESCRIPTOR_HEAP_DESC hd = {0}; hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV; hd.NumDescriptors = 1;
   ID3D12DescriptorHeap *dh = NULL;
   hr = ID3D12Device_CreateDescriptorHeap(device, &hd, &IID_ID3D12DescriptorHeap, (void **)&dh);
   if (FAILED(hr)) return failed("DX12 RTV heap", hr);
   D3D12_CPU_DESCRIPTOR_HANDLE handle = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(dh);
   ID3D12Device_CreateRenderTargetView(device, image, NULL, handle);
   ID3D12GraphicsCommandList_ClearRenderTargetView(list, handle, clear_color, 0, NULL);
   D3D12_RESOURCE_BARRIER barrier = {0}; barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
   barrier.Transition.pResource = image; barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
   barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
   barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
   ID3D12GraphicsCommandList_ResourceBarrier(list, 1, &barrier);
   D3D12_TEXTURE_COPY_LOCATION dst = {0}, src = {0};
   dst.pResource = readback; dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
   dst.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
   dst.PlacedFootprint.Footprint.Width = WIDTH; dst.PlacedFootprint.Footprint.Height = HEIGHT;
   dst.PlacedFootprint.Footprint.Depth = 1; dst.PlacedFootprint.Footprint.RowPitch = WIDTH * 4;
   src.pResource = image; src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
   ID3D12GraphicsCommandList_CopyTextureRegion(list, &dst, 0, 0, 0, &src, NULL);
   hr = ID3D12GraphicsCommandList_Close(list);
   if (FAILED(hr)) return failed("DX12 close", hr);
   ID3D12CommandList *lists[] = {(ID3D12CommandList *)list};
   ID3D12CommandQueue_ExecuteCommandLists(queue, 1, lists);
   ID3D12Fence *fence = NULL;
   hr = ID3D12Device_CreateFence(device, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void **)&fence);
   if (FAILED(hr)) return failed("DX12 fence", hr);
   HANDLE event = CreateEventA(NULL, FALSE, FALSE, NULL);
   if (!event) return failed("DX12 event", HRESULT_FROM_WIN32(GetLastError()));
   hr = ID3D12CommandQueue_Signal(queue, fence, 1);
   if (FAILED(hr)) return failed("DX12 signal", hr);
   hr = ID3D12Fence_SetEventOnCompletion(fence, 1, event);
   if (FAILED(hr)) return failed("DX12 wait setup", hr);
   if (WaitForSingleObject(event, 15000) != WAIT_OBJECT_0) return failed("DX12 wait", E_FAIL);
   D3D12_RANGE range = {0, WIDTH * HEIGHT * 4};
   void *data = NULL;
   hr = ID3D12Resource_Map(readback, 0, &range, &data);
   if (FAILED(hr)) return failed("DX12 Map", hr);
   int result = pixels(data, WIDTH * 4);
   ID3D12Resource_Unmap(readback, 0, NULL); CloseHandle(event);
   ID3D12Fence_Release(fence); ID3D12DescriptorHeap_Release(dh); ID3D12Resource_Release(readback);
   ID3D12Resource_Release(image); ID3D12GraphicsCommandList_Release(list);
   ID3D12CommandAllocator_Release(allocator); ID3D12CommandQueue_Release(queue); ID3D12Device_Release(device);
   return result;
}

int main(int argc, char **argv)
{
   if (argc == 3 && !freopen(argv[2], "w", stdout)) return 3;
   setvbuf(stdout, NULL, _IONBF, 0);
   if (argc != 2 && argc != 3) return 2;
   printf("d3d_runtime_start mode=%s pointer_bits=%u\n", argv[1], (unsigned)(sizeof(void *) * 8));
   HWND window = NULL;
   if (!strcmp(argv[1], "dx11") || !strcmp(argv[1], "dx12")) {
      WNDCLASSA cls = {0};
      cls.lpfnWndProc = probe_window_proc;
      cls.hInstance = GetModuleHandleA(NULL);
      cls.lpszClassName = "QuasarRuntimeProbe";
      if (!RegisterClassA(&cls)) return failed("RegisterClass", HRESULT_FROM_WIN32(GetLastError()));
      window = CreateWindowExA(0, cls.lpszClassName, "Quasar runtime validation", WS_POPUP,
                                0, 0, 1, 1, NULL, NULL, cls.hInstance, NULL);
      if (!window) return failed("CreateWindow", HRESULT_FROM_WIN32(GetLastError()));
   }
   int result = !strcmp(argv[1], "cpu") ? cpu() : !strcmp(argv[1], "dx11") ? dx11() :
                !strcmp(argv[1], "dx12") ? dx12() : 2;
   printf("d3d_runtime_probe=%s mode=%s pointer_bits=%u\n", result ? "FAIL" : "PASS", argv[1], (unsigned)(sizeof(void *) * 8));
   if (window) DestroyWindow(window);
   return result;
}
