// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// windows_window.c: the window on Windows. It is a popup window with a sizing frame and no non-client area. Thus the
// client is the whole window. The system drags, snaps and sizes it by the window's answers to the hit test. The
// compositor rounds its corners and draws its border of one pixel.
//
// The graphics device flips the window's raster, or the code copies it into the client as a 32-bit bitmap from the
// top down. A message to the window wakes its thread, also in the system's own drag loop. The window's monitor gives
// the scale and the refresh rate. This file keeps the records of the three windows that can be at once
//
// As every file of the platform, it compiles to nothing on a system that is not its own
#if defined(_WIN32)
#define _WIN32_WINNT 0x0A00
#define UNICODE
#define _UNICODE
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/system_calls/system_calls.h"
#include "../../text/messages/messages.h"
#include "../../window/system.h"
#include "../../window/window_thread/window_thread_calls.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "memoria_operor/memoria_operor.h"

// the numbers of input_event.h for the modifier keys, before the header of Windows defines the same names
enum
{
    SYSTEM_MOD_ALT = MOD_ALT,
    SYSTEM_MOD_CONTROL = MOD_CONTROL,
    SYSTEM_MOD_SHIFT = MOD_SHIFT
};

#include "windows_pad.h"

#define COBJMACROS
#include <windows.h>

#include <d3d12.h>
#include <dxgi1_6.h>

#include <dwmapi.h>
#include <windowsx.h>

_Static_assert((MOD_ALT == SYSTEM_MOD_ALT) && (MOD_CONTROL == SYSTEM_MOD_CONTROL) && (MOD_SHIFT == SYSTEM_MOD_SHIFT),
               "windows_window.c: input_event.h gives a modifier key the number that the header of Windows gives it");

// The graphics device that flips the frames. It holds whether the device is ready, the device and its queue, and the
// allocator and the list that record a copy. It holds the fence for a wait on a copy, with its event and last value.
// It also holds the swapchain, its two buffers and their size. Last, it holds the heap over the framebuffer pages,
// those pages, and a buffer over each framebuffer with its place in them.
//
// The swapchain keeps each buffer's pixels between presents. `stale` holds, for each buffer, the rectangle where its
// pixels differ from the raster. A flip copies that rectangle alone.
typedef struct
{
    int ready;
    ID3D12Device3 *device;
    ID3D12CommandQueue *queue;
    ID3D12CommandAllocator *allocator;
    ID3D12GraphicsCommandList *list;
    ID3D12Fence *fence;
    HANDLE fence_event;
    unsigned long long fence_value;
    IDXGISwapChain3 *chain;
    ID3D12Resource *back[2];
    Rect stale[2];
    unsigned int back_width;
    unsigned int back_height;
    ID3D12Heap *heap;
    void *heap_pages;
    ID3D12Resource *positioned[2];
    unsigned long long positioned_at[2];
} SystemDevice;
struct System
{
    int taken;
    HWND window;
    const SystemEvents *events;
    void *context;
    Raster displayed;
    int closed;
    unsigned short high_surrogate;
    unsigned int mods;
    // the modifier that went down with no other modifier down, and with no key or button since. 0 for none
    unsigned int mods_alone;
    unsigned int frame_ms;
    SystemDevice device;
    int device_tried;
    DWORD leave_watched;
    int owner;
    int min_width;
    int min_height;
    // the window a modal window disables while it is, EMBED_NULL for a window that is not modal
    HWND modal_owner;
    // the wheel's units turned down that make no whole notch yet, kept for the next turn's count of rows
    int wheel_rest;
    // whether the system moves or sizes the window, its own cursor shown for it. Also whether a size came during that
    // drag, and whether the system minimized the window, off the screen
    int sizing;
    int resized;
    int minimized;
    // whether the window reads the raw input of the mouse, and whether the window locks the pointer in its middle
    int raw;
    int locked;
    // whether the compositor keeps the window out of sight until the window's first frame shows in it
    int cloaked;
    // 1 where the system draws the window's caption, controls and frame, View's System Title Bar. The client is then
    // the system's own client, and the system answers the hits off it
    int decorated;
    // 1 while a wake is in the queue of the window, 0 from the moment that the window takes it
    embed_atomic_word wake_posted;
};
// the message another thread posts to wake the window's thread
#define WAKE_MESSAGE (WM_APP + 1u)
// the rows one notch of the wheel scrolls
#define WHEEL_ROWS 3
// the windows that are at once: the main one, Preferences' and the dialog's
#define SYSTEM_WINDOWS 3u

static System s_systems[SYSTEM_WINDOWS];

// the boundary that each buffer of a framebuffer starts on in its heap, and the bytes that the pitch of a copied row
// steps by
#define SYSTEM_PLACE (64ULL << 10u)
#define SYSTEM_ROW_STEP 256u

// the COM object released where there is one, and the pointer left EMBED_NULL
#define SYSTEM_RELEASED(object_, release_)                                                                             \
    do                                                                                                                 \
    {                                                                                                                  \
        if ((object_) != EMBED_NULL)                                                                                   \
        {                                                                                                              \
            release_(object_);                                                                                         \
            (object_) = EMBED_NULL;                                                                                    \
        }                                                                                                              \
    } while (0)

typedef struct
{
    SystemDevice *device;
    HWND window;
    const Raster *raster;
    System *system;
    const System *system_read;
    WPARAM key;
    int repeated;
    int down;
    int repeat;
    char *name;
    unsigned long long capacity;
    WPARAM unit;
    HDC context;
    unsigned int from;
    unsigned int rows;
    unsigned int left;
    unsigned int columns;
    DWORD flags;
    unsigned int hit;
    int active;
    HWND owner;
    void *pages;
    const WindowPosition *place;
    const char *title;
    const SystemEvents *events;
    void *context_bytess;
    VerbaLinea *err_msg;
    MSG *message;
    HRAWINPUT raw;
    Rect part;
    Rect other;
} SystemWindowsCtx;

// the monitors in the system's order, as many as MONITORS, and their count
typedef struct
{
    HMONITOR monitors[MONITORS];
    unsigned int count;
} SystemMonitorList;
// the buffers of the device and of the swapchain let go, and the heap with them, after the queue completes every copy
EMBED_INLINE void system_surfaces_release(const SystemWindowsCtx *args)
{
    if ((args->device->queue != EMBED_NULL) && (args->device->fence != EMBED_NULL))
    {
        args->device->fence_value += 1ULL;
        ID3D12CommandQueue_Signal(args->device->queue, args->device->fence, args->device->fence_value);
        if (ID3D12Fence_GetCompletedValue(args->device->fence) < args->device->fence_value)
        {
            ID3D12Fence_SetEventOnCompletion(args->device->fence, args->device->fence_value, args->device->fence_event);
            WaitForSingleObject(args->device->fence_event, INFINITE);
        }
    }
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        SYSTEM_RELEASED(args->device->positioned[at], ID3D12Resource_Release);
        args->device->positioned_at[at] = 0ULL;
    }
    SYSTEM_RELEASED(args->device->heap, ID3D12Heap_Release);
    args->device->heap_pages = EMBED_NULL;
}

// the swapchain's buffers let go
EMBED_INLINE void system_back_release(const SystemWindowsCtx *args)
{
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        SYSTEM_RELEASED(args->device->back[at], ID3D12Resource_Release);
    }
}

// the device let go whole
EMBED_INLINE void system_device_release(const SystemWindowsCtx *args)
{
    system_surfaces_release(args);
    system_back_release(args);
    SYSTEM_RELEASED(args->device->chain, IDXGISwapChain3_Release);
    SYSTEM_RELEASED(args->device->list, ID3D12GraphicsCommandList_Release);
    SYSTEM_RELEASED(args->device->allocator, ID3D12CommandAllocator_Release);
    SYSTEM_RELEASED(args->device->fence, ID3D12Fence_Release);
    SYSTEM_RELEASED(args->device->queue, ID3D12CommandQueue_Release);
    SYSTEM_RELEASED(args->device->device, ID3D12Device3_Release);
    if (args->device->fence_event != EMBED_NULL)
    {
        CloseHandle(args->device->fence_event);
        args->device->fence_event = EMBED_NULL;
    }
    args->device->ready = 0;
}

// the device made for `window`: its queue, the allocator and the list of its copy, and its fence. It also has a flip
// swapchain of two buffers over the window. The call first opens a heap over `pages`. A device that cannot read pages
// where they lie refuses the heap before a swapchain is over the window. The return is 1, or 0 with nothing made
EMBED_INLINE int system_device_init(const SystemWindowsCtx *args)
{
    memor.set(&(MemoriaCfg){.dst = args->device, .val = 0, .bytes = EMBED_SIZEOF(*args->device)});
    ID3D12Device *made = EMBED_NULL;
    if (FAILED(D3D12CreateDevice(EMBED_NULL, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&made)))
    {
        return 0;
    }
    const HRESULT requested = ID3D12Device_QueryInterface(made, &IID_ID3D12Device3, (void **)&args->device->device);
    ID3D12Device_Release(made);
    if (FAILED(requested))
    {
        return 0;
    }
    ID3D12Heap *trial_heap = EMBED_NULL;
    const int pinned = SUCCEEDED(ID3D12Device3_OpenExistingHeapFromAddress(args->device->device, args->pages,
                                                                           &IID_ID3D12Heap, (void **)&trial_heap));
    SYSTEM_RELEASED(trial_heap, ID3D12Heap_Release);
    D3D12_COMMAND_QUEUE_DESC queue_desc;
    memor.set(&(MemoriaCfg){.dst = &queue_desc, .val = 0, .bytes = EMBED_SIZEOF(queue_desc)});
    queue_desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    IDXGIFactory4 *factory = EMBED_NULL;
    IDXGISwapChain1 *chain = EMBED_NULL;
    DXGI_SWAP_CHAIN_DESC1 chain_desc;
    memor.set(&(MemoriaCfg){.dst = &chain_desc, .val = 0, .bytes = EMBED_SIZEOF(chain_desc)});
    chain_desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    chain_desc.SampleDesc.Count = 1u;
    chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    chain_desc.BufferCount = 2u;
    chain_desc.Scaling = DXGI_SCALING_NONE;
    chain_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    chain_desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    args->device->fence_event = CreateEventW(EMBED_NULL, FALSE, FALSE, EMBED_NULL);
    const int created_all =
        pinned && (args->device->fence_event != EMBED_NULL) &&
        SUCCEEDED(ID3D12Device3_CreateCommandQueue(args->device->device, &queue_desc, &IID_ID3D12CommandQueue,
                                                   (void **)&args->device->queue)) &&
        SUCCEEDED(ID3D12Device3_CreateCommandAllocator(args->device->device, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                       &IID_ID3D12CommandAllocator,
                                                       (void **)&args->device->allocator)) &&
        SUCCEEDED(ID3D12Device3_CreateCommandList(args->device->device, 0u, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                  args->device->allocator, EMBED_NULL, &IID_ID3D12GraphicsCommandList,
                                                  (void **)&args->device->list)) &&
        SUCCEEDED(ID3D12GraphicsCommandList_Close(args->device->list)) &&
        SUCCEEDED(ID3D12Device3_CreateFence(args->device->device, 0ULL, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence,
                                            (void **)&args->device->fence)) &&
        SUCCEEDED(CreateDXGIFactory2(0u, &IID_IDXGIFactory4, (void **)&factory)) &&
        SUCCEEDED(IDXGIFactory4_CreateSwapChainForHwnd(factory, (IUnknown *)args->device->queue, args->window,
                                                       &chain_desc, EMBED_NULL, EMBED_NULL, &chain)) &&
        SUCCEEDED(IDXGISwapChain1_QueryInterface(chain, &IID_IDXGISwapChain3, (void **)&args->device->chain));
    if (factory != EMBED_NULL)
    {
        IDXGIFactory4_MakeWindowAssociation(factory, args->window, DXGI_MWA_NO_ALT_ENTER);
        IDXGIFactory4_Release(factory);
    }
    SYSTEM_RELEASED(chain, IDXGISwapChain1_Release);
    if (!created_all)
    {
        system_device_release(args);
        return 0;
    }
    args->device->ready = 1;
    return 1;
}

// the swapchain's buffers sized to `window`'s client and taken: 1, or 0 where they could not be
EMBED_INLINE int system_back_resize(const SystemWindowsCtx *args)
{
    RECT client;
    GetClientRect(args->window, &client);
    // the client's sides are not negative and far inside what an unsigned int holds
    const unsigned int width = (unsigned int)(client.right - client.left);
    const unsigned int height = (unsigned int)(client.bottom - client.top);
    if ((width == 0u) || (height == 0u))
    {
        return 0;
    }
    if ((args->device->back[0] != EMBED_NULL) && (width == args->device->back_width) &&
        (height == args->device->back_height))
    {
        return 1;
    }
    system_surfaces_release(args);
    system_back_release(args);
    if (FAILED(IDXGISwapChain3_ResizeBuffers(args->device->chain, 2u, width, height, DXGI_FORMAT_B8G8R8A8_UNORM, 0u)))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if (FAILED(IDXGISwapChain3_GetBuffer(args->device->chain, at, &IID_ID3D12Resource,
                                             (void **)&args->device->back[at])))
        {
            system_back_release(args);
            return 0;
        }
    }
    args->device->back_width = width;
    args->device->back_height = height;
    // new buffers hold no pixels of the raster: each flip into one of them copies the whole buffer first
    args->device->stale[0] = (Rect){0, 0, (int)width, (int)height};
    args->device->stale[1] = args->device->stale[0];
    return 1;
}

// the buffer over the pixels of `raster`, in the heap over its pages. Where the open heap is over other pages, the call
// opens a heap over these. The return is the buffer, or EMBED_NULL where the device refuses it
EMBED_INLINE ID3D12Resource *system_position(const SystemWindowsCtx *args)
{
    if (args->device->heap_pages != args->raster->pages)
    {
        system_surfaces_release(args);
        if (FAILED(ID3D12Device3_OpenExistingHeapFromAddress(args->device->device, args->raster->pages, &IID_ID3D12Heap,
                                                             (void **)&args->device->heap)))
        {
            return EMBED_NULL;
        }
        args->device->heap_pages = args->raster->pages;
    }
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        if ((args->device->positioned[at] != EMBED_NULL) &&
            (args->device->positioned_at[at] == args->raster->positioned))
        {
            return args->device->positioned[at];
        }
    }
    const unsigned int entry = (args->device->positioned[0] == EMBED_NULL) ? 0u : 1u;
    SYSTEM_RELEASED(args->device->positioned[entry], ID3D12Resource_Release);
    D3D12_RESOURCE_DESC desc;
    memor.set(&(MemoriaCfg){.dst = &desc, .val = 0, .bytes = EMBED_SIZEOF(desc)});
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    // the buffer reaches from the place of the raster to the end of the region. Thus it holds the raster at any size
    // that its capacity fits. The device copies a resized raster in the same region through the same buffer
    desc.Width = (UINT64)(args->raster->pages_bytes - args->raster->positioned);
    desc.Height = 1u;
    desc.DepthOrArraySize = 1u;
    desc.MipLevels = 1u;
    desc.SampleDesc.Count = 1u;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_CROSS_ADAPTER;
    if (FAILED(ID3D12Device3_CreatePlacedResource(args->device->device, args->device->heap, args->raster->positioned,
                                                  &desc, D3D12_RESOURCE_STATE_COMMON, EMBED_NULL, &IID_ID3D12Resource,
                                                  (void **)&args->device->positioned[entry])))
    {
        return EMBED_NULL;
    }
    args->device->positioned_at[entry] = args->raster->positioned;
    return args->device->positioned[entry];
}

// The least rectangle that holds `part` and `other`. Where one of them is empty, it is the other.
EMBED_INLINE Rect system_rect_join(const SystemWindowsCtx *args)
{
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->part))
    {
        return args->other;
    }
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->other))
    {
        return args->part;
    }
    const int left = (args->part.x < args->other.x) ? args->part.x : args->other.x;
    const int top = (args->part.y < args->other.y) ? args->part.y : args->other.y;
    const int part_right = args->part.x + args->part.width;
    const int other_right = args->other.x + args->other.width;
    const int part_bottom = args->part.y + args->part.height;
    const int other_bottom = args->other.y + args->other.height;
    const int right = (part_right > other_right) ? part_right : other_right;
    const int bottom = (part_bottom > other_bottom) ? part_bottom : other_bottom;
    return (Rect){left, top, right - left, bottom - top};
}

// The device copies `raster` from where it lies into a buffer of the swapchain, and flips it onto the screen. The copy
// is complete before the call returns, and the caller can draw into the raster again. The return is 1, or 0 where the
// device cannot copy, and the draw calls of the system then take the raster. The call makes the device when the first
// raster with pages comes, on the main window alone. `part` is the rectangle of the raster that changed after the last
// flip. It is the whole raster where all of it changed
static int system_flip(const SystemWindowsCtx *args)
{
    SystemDevice *const device = &args->system->device;
    if (!device->ready && !args->system->owner && !args->system->device_tried && (args->raster->pages != EMBED_NULL))
    {
        (void)EMBED_CALL(system_device_init, SystemWindowsCtx, .device = device, .window = args->system->window,
                         .pages = args->raster->pages);
        args->system->device_tried = 1;
    }
    if (!device->ready || (args->raster->pages == EMBED_NULL) ||
        (((unsigned long long)args->raster->width * EMBED_SIZEOF(Color)) % SYSTEM_ROW_STEP != 0ULL) ||
        !EMBED_CALL(system_back_resize, SystemWindowsCtx, .device = device, .window = args->system->window))
    {
        return 0;
    }
    ID3D12Resource *const source =
        EMBED_CALL(system_position, SystemWindowsCtx, .device = device, .raster = args->raster);
    if (source == EMBED_NULL)
    {
        return 0;
    }
    const UINT index = IDXGISwapChain3_GetCurrentBackBufferIndex(device->chain);
    ID3D12Resource *const target = device->back[index];
    // The raster and the buffers are far inside what an int holds. The part changed in each buffer. Thus each buffer
    // takes it into its stale rectangle. The target buffer then takes its whole stale rectangle from the raster.
    const Rect shown = {
        0, 0, (int)((args->raster->width < device->back_width) ? args->raster->width : device->back_width),
        (int)((args->raster->height < device->back_height) ? args->raster->height : device->back_height)};
    const Rect part = platform_rect_intersect(&(RasterOneCfg){.one = args->part, .other = shown});
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        device->stale[at] = platform_rect_intersect(&(RasterOneCfg){
            .one = EMBED_CALL(system_rect_join, SystemWindowsCtx, .part = part, .other = device->stale[at]),
            .other = shown});
    }
    const Rect copied = device->stale[index];
    device->stale[index] = (Rect){0, 0, 0, 0};
    ID3D12CommandAllocator_Reset(device->allocator);
    ID3D12GraphicsCommandList_Reset(device->list, device->allocator, EMBED_NULL);
    D3D12_RESOURCE_BARRIER barrier;
    memor.set(&(MemoriaCfg){.dst = &barrier, .val = 0, .bytes = EMBED_SIZEOF(barrier)});
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = target;
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
    ID3D12GraphicsCommandList_ResourceBarrier(device->list, 1u, &barrier);
    D3D12_TEXTURE_COPY_LOCATION to;
    memor.set(&(MemoriaCfg){.dst = &to, .val = 0, .bytes = EMBED_SIZEOF(to)});
    to.pResource = target;
    to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    to.SubresourceIndex = 0u;
    D3D12_TEXTURE_COPY_LOCATION from;
    memor.set(&(MemoriaCfg){.dst = &from, .val = 0, .bytes = EMBED_SIZEOF(from)});
    from.pResource = source;
    from.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    from.PlacedFootprint.Offset = 0ULL;
    from.PlacedFootprint.Footprint.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    from.PlacedFootprint.Footprint.Width = args->raster->width;
    from.PlacedFootprint.Footprint.Height = args->raster->height;
    from.PlacedFootprint.Footprint.Depth = 1u;
    from.PlacedFootprint.Footprint.RowPitch = args->raster->width * (UINT)EMBED_SIZEOF(Color);
    // the stale rectangle lies inside the shown one, and thus its sides are not negative
    const D3D12_BOX box = {
        (UINT)copied.x, (UINT)copied.y, 0u, (UINT)(copied.x + copied.width), (UINT)(copied.y + copied.height), 1u};
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = copied))
    {
        ID3D12GraphicsCommandList_CopyTextureRegion(device->list, &to, (UINT)copied.x, (UINT)copied.y, 0u, &from, &box);
    }
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
    ID3D12GraphicsCommandList_ResourceBarrier(device->list, 1u, &barrier);
    if (FAILED(ID3D12GraphicsCommandList_Close(device->list)))
    {
        return 0;
    }
    ID3D12CommandList *const lists[1] = {(ID3D12CommandList *)device->list};
    ID3D12CommandQueue_ExecuteCommandLists(device->queue, 1u, lists);
    device->fence_value += 1ULL;
    ID3D12CommandQueue_Signal(device->queue, device->fence, device->fence_value);
    // The compositor takes the part alone as changed. A part that covers the shown rectangle presents whole.
    RECT dirty = {part.x, part.y, part.x + part.width, part.y + part.height};
    const int partial = ((part.width != shown.width) || (part.height != shown.height)) &&
                        !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = part);
    const DXGI_PRESENT_PARAMETERS parameters = {.DirtyRectsCount = partial ? 1u : 0u,
                                                .pDirtyRects = partial ? &dirty : EMBED_NULL};
    const HRESULT displayed = IDXGISwapChain3_Present1(device->chain, 1u, 0u, &parameters);
    if (ID3D12Fence_GetCompletedValue(device->fence) < device->fence_value)
    {
        ID3D12Fence_SetEventOnCompletion(device->fence, device->fence_value, device->fence_event);
        WaitForSingleObject(device->fence_event, INFINITE);
    }
    return SUCCEEDED(displayed);
}

// the milliseconds of one refresh of `window`'s monitor, whole, at least one; 1000 / 60 where the monitor does not
// say its rate
EMBED_INLINE unsigned int system_frame_ms_get(const SystemWindowsCtx *args)
{
    MONITORINFOEXW info;
    memor.set(&(MemoriaCfg){.dst = &info, .val = 0, .bytes = EMBED_SIZEOF(info)});
    info.cbSize = EMBED_SIZEOF(info);
    DEVMODEW mode;
    memor.set(&(MemoriaCfg){.dst = &mode, .val = 0, .bytes = EMBED_SIZEOF(mode)});
    mode.dmSize = EMBED_SIZEOF(mode);
    unsigned int hertz = 60u;
    if (GetMonitorInfoW(MonitorFromWindow(args->window, MONITOR_DEFAULTTONEAREST), (MONITORINFO *)&info) &&
        EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) && (mode.dmDisplayFrequency > 1u))
    {
        hertz = mode.dmDisplayFrequency;
    }
    return (1000u + hertz - 1u) / hertz;
}

// the modifier keys down, as system.h names them. The window reads them from the messages of the keys as they come.
// Thus a key message that the window gets has the modifiers that came before it. The window also reads them from the
// state of the keyboard when it takes the focus
EMBED_INLINE unsigned int system_mods(const SystemWindowsCtx *args)
{
    return args->system_read->mods;
}

static unsigned int system_mods_of_keyboard(void)
{
    return ((GetKeyState(VK_SHIFT) < 0) ? MOD_SHIFT : 0u) | ((GetKeyState(VK_CONTROL) < 0) ? MOD_CONTROL : 0u) |
           ((GetKeyState(VK_MENU) < 0) ? MOD_ALT : 0u);
}

// a modifier key's message applied to the modifier keys down: 1 where the key is a modifier, else 0
EMBED_INLINE int system_modifier_key(const SystemWindowsCtx *args)
{
    unsigned int bit;
    if ((args->key == VK_SHIFT) || (args->key == VK_LSHIFT) || (args->key == VK_RSHIFT))
    {
        bit = MOD_SHIFT;
    }
    else if ((args->key == VK_CONTROL) || (args->key == VK_LCONTROL) || (args->key == VK_RCONTROL))
    {
        bit = MOD_CONTROL;
    }
    else if ((args->key == VK_MENU) || (args->key == VK_LMENU) || (args->key == VK_RMENU))
    {
        bit = MOD_ALT;
    }
    else
    {
        bit = 0u;
    }
    if (bit == 0u)
    {
        return 0;
    }
    // A modifier that comes down alone and goes up with no key or button between is a tap. A tap of the shift key
    // goes to the window as the key `Shift`, as Shift Shift names two taps. A modifier that stays down repeats, and
    // stays alone
    if (args->down && ((args->system->mods & bit) == 0u))
    {
        args->system->mods_alone = (args->system->mods == 0u) ? bit : 0u;
    }
    const int tapped = !args->down && (args->system->mods_alone == MOD_SHIFT) && (bit == MOD_SHIFT);
    args->system->mods_alone = args->down ? args->system->mods_alone : 0u;
    args->system->mods = args->down ? (args->system->mods | bit) : (args->system->mods & ~bit);
    if (tapped)
    {
        EMBED_CALL(args->system->events->input, EachInputCfg, .context = args->system->context,
                   .input = KEY_INPUT("Shift"));
    }
    return 1;
}

// the name of a virtual key as the editor of the page names a key, into `name`, which has room for `capacity`. The
// return is 1, or 0 for a key that has no name, such as a modifier
EMBED_INLINE int system_key_by_name(const SystemWindowsCtx *args)
{
    WPARAM key = args->key;
    char *name = args->name;
    static const struct
    {
        WPARAM key;
        const char *name;
    } s_named[] = {{VK_LEFT, "Left"},     {VK_RIGHT, "Right"},   {VK_UP, "Up"},
                   {VK_DOWN, "Down"},     {VK_HOME, "Home"},     {VK_END, "End"},
                   {VK_PRIOR, "PageUp"},  {VK_NEXT, "PageDown"}, {VK_BACK, "Backspace"},
                   {VK_DELETE, "Delete"}, {VK_RETURN, "Enter"},  {VK_TAB, "Tab"},
                   {VK_ESCAPE, "Escape"}, {VK_SPACE, "Space"},   {VK_INSERT, "Insert"},
                   {VK_OEM_4, "["},       {VK_OEM_6, "]"},       {VK_OEM_2, "/"},
                   {VK_OEM_5, "\\"},      {VK_OEM_PERIOD, "."},  {VK_OEM_COMMA, ","},
                   {VK_OEM_1, ";"},       {VK_OEM_7, "'"},       {VK_OEM_3, "`"},
                   {VK_OEM_MINUS, "-"},   {VK_OEM_PLUS, "="},    {VK_APPS, "ContextMenu"},
                   {VK_ADD, "+"},         {VK_SUBTRACT, "-"}};
    VerbaLinea line = {name, args->capacity, 0ULL};
    for (unsigned int at = 0u; at < EMBED_SIZEOF(s_named) / EMBED_SIZEOF(s_named[0]); at += 1u)
    {
        if (s_named[at].key == key)
        {
            mmgr_line_put(&line, s_named[at].name);
            return mmgr_line_finish(&line) != 0ULL;
        }
    }
    // Explicit cast reads the byte as its code point
    if (((((key) < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)(key)}))) ||
        ((((key) < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)(key)}))))
    {
        // a character's or a digit's virtual key is its own character
        mmgr_line_ch(&line, (char)key);
        return mmgr_line_finish(&line) != 0ULL;
    }
    if ((key >= VK_F1) && (key <= VK_F24))
    {
        mmgr_line_ch(&line, 'F');
        mmgr_line_decimal(&line, (unsigned long long)(key - VK_F1) + 1ULL, 1u);
        return mmgr_line_finish(&line) != 0ULL;
    }
    return 0;
}

// a key press passed to the window, the modifier keys down written before its name. `repeated` is 1 where the reader
// holds the key down and the system sends it again
EMBED_INLINE void system_key_press(const SystemWindowsCtx *args)
{
    char own[32];
    if (!EMBED_CALL(system_key_by_name, SystemWindowsCtx, .key = args->key, .name = own, .capacity = EMBED_SIZEOF(own)))
    {
        return;
    }
    const unsigned int mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = args->system);
    char named[48];
    VerbaLinea line = {named, EMBED_SIZEOF(named), 0ULL};
    mmgr_line_put(&line, (mods & MOD_CONTROL) ? "Mod+" : "");
    mmgr_line_put(&line, (mods & MOD_ALT) ? "Alt+" : "");
    mmgr_line_put(&line, (mods & MOD_SHIFT) ? "Shift+" : "");
    mmgr_line_put(&line, own);
    (void)mmgr_line_finish(&line);
    EMBED_CALL(args->system->events->input, EachInputCfg, .context = args->system->context,
               // a repeat is 0 or 1
               .input = &(Input){.type = INPUT_KEY, .name = named, .repeat = (unsigned int)args->repeated});
}

// A key pressed, `down` 1, or let go, `down` 0, given to the window by the bare name of the key. A modifier key goes
// as `Shift`, `Control` or `Alt`. A key that has no name goes nowhere. `repeat` is 1 for a press that the system sends
// again while the key stays down
EMBED_INLINE void system_key_moved(const SystemWindowsCtx *args)
{
    char own[32];
    const char *bare = own;
    if ((args->key == VK_SHIFT) || (args->key == VK_LSHIFT) || (args->key == VK_RSHIFT))
    {
        bare = "Shift";
    }
    else if ((args->key == VK_CONTROL) || (args->key == VK_LCONTROL) || (args->key == VK_RCONTROL))
    {
        bare = "Control";
    }
    else if ((args->key == VK_MENU) || (args->key == VK_LMENU) || (args->key == VK_RMENU))
    {
        bare = "Alt";
    }
    else if (!EMBED_CALL(system_key_by_name, SystemWindowsCtx, .key = args->key, .name = own,
                         .capacity = EMBED_SIZEOF(own)))
    {
        return;
    }
    const unsigned int mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = args->system);
    // Explicit cast reads the flag of the repeat, 0 or 1, as the count of the input
    const Input *const input =
        args->down ? KEY_PRESSED_INPUT(bare, mods, (unsigned int)args->repeat) : KEY_RELEASED_INPUT(bare, mods);
    EMBED_CALL(args->system->events->input, EachInputCfg, .context = args->system->context, .input = input);
}

// a typed character that the window gets as UTF-8, with a surrogate pair joined across its two messages. A control
// character, and a character typed with the control key down, are keys and not text
EMBED_INLINE void system_char_type(const SystemWindowsCtx *args)
{
    if ((args->unit < 0x20u) || (args->unit == 0x7fu) || ((args->system->mods & (MOD_CONTROL | MOD_ALT)) != 0u))
    {
        return;
    }
    unsigned int character = (unsigned int)args->unit;
    if ((args->unit >= 0xd800u) && (args->unit <= 0xdbffu))
    {
        // the high surrogate waits for its low one
        args->system->high_surrogate = (unsigned short)args->unit;
        return;
    }
    if ((args->unit >= 0xdc00u) && (args->unit <= 0xdfffu))
    {
        if (args->system->high_surrogate == 0u)
        {
            return;
        }
        character = 0x10000u + (((unsigned int)args->system->high_surrogate - 0xd800u) << 10u) +
                    ((unsigned int)args->unit - 0xdc00u);
        args->system->high_surrogate = 0u;
    }
    char text[8];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &line, .character = character);
    EMBED_CALL(args->system->events->input, EachInputCfg, .context = args->system->context,
               .input = TEXT_INPUT(text, line.at));
}

static const wchar_t s_class[] = L"orior_window";

// the scale of `window`'s monitor
EMBED_INLINE int system_scale_get(const SystemWindowsCtx *args)
{
    // a monitor's dots an inch over 96, as a percent, far inside what an int represents
    return (int)(((GetDpiForWindow(args->window) * 100u) + 48u) / 96u);
}

// the pixels of `window`'s sizing frame a side, at its monitor's scale
EMBED_INLINE int system_frame_get(const SystemWindowsCtx *args)
{
    const UINT dots = GetDpiForWindow(args->window);
    return GetSystemMetricsForDpi(SM_CXFRAME, dots) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dots);
}

// The raster displayed blitted into `context`: its `rows` rows from the row `from`, and in them its `columns` columns
// from the column `left`. The bitmap holds those rows alone. A `columns` of 0 blits the whole width
EMBED_INLINE void system_blit(const SystemWindowsCtx *args)
{
    const Raster *const raster = &args->system->displayed;
    if ((raster->pixels == EMBED_NULL) || (args->from >= raster->height) || (args->rows == 0u) ||
        (args->left >= raster->width))
    {
        return;
    }
    const unsigned int count = (args->rows < raster->height - args->from) ? args->rows : raster->height - args->from;
    const unsigned int room = raster->width - args->left;
    const unsigned int across = ((args->columns != 0u) && (args->columns < room)) ? args->columns : room;
    BITMAPINFO info;
    memor.set(&(MemoriaCfg){.dst = &info, .val = 0, .bytes = EMBED_SIZEOF(info)});
    info.bmiHeader.biSize = EMBED_SIZEOF(info.bmiHeader);
    // a raster's sides are far inside what a LONG represents; a negative height positions the rows top down
    info.bmiHeader.biWidth = (LONG)raster->width;
    info.bmiHeader.biHeight = -(LONG)count;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    // the row's and the column's places are far inside what an int represents
    SetDIBitsToDevice(args->context, (int)args->left, (int)args->from, across, count, (int)args->left, 0, 0u, count,
                      &raster->pixels[args->from * raster->width], &info, DIB_RGB_COLORS);
}

// the call asks the system to tell when the pointer leaves the client or the frame, as `flags` names. It asks only
// where the window did not ask that already
EMBED_INLINE void system_leave_watch(const SystemWindowsCtx *args)
{
    if (args->system->leave_watched != args->flags)
    {
        // A move comes while the cursor is off the window where the capture holds a drag, or where another program
        // posts the move. A watch begun there posts its leave at once, a leave for each move. The watch begins only
        // while the cursor is over the window, and the cursor leaves it once from there
        POINT at;
        RECT frame;
        if (!GetCursorPos(&at) || !GetWindowRect(args->window, &frame) || !PtInRect(&frame, at))
        {
            return;
        }
        TRACKMOUSEEVENT track = {EMBED_SIZEOF(track), args->flags, args->window, 0u};
        args->system->leave_watched = TrackMouseEvent(&track) ? args->flags : 0u;
    }
}

// the pointer gone from the client or the frame. The call tells the window only where the pointer is off the window
// altogether. A move from the client onto the frame is no leave
EMBED_INLINE void system_pointer_leave(const SystemWindowsCtx *args)
{
    POINT at;
    RECT frame;
    if (GetCursorPos(&at) && GetWindowRect(args->window, &frame) && !PtInRect(&frame, at))
    {
        EMBED_CALL(args->system->events->input, EachInputCfg, .context = args->system->context, .input = LEFT_INPUT());
    }
}

// the hit test's answer as the system names the places
EMBED_INLINE LRESULT system_hit_code(const SystemWindowsCtx *args)
{
    static const LRESULT s_codes[13] = {HTCLIENT, HTCAPTION, HTLEFT,     HTRIGHT,      HTTOP,
                                        HTBOTTOM, HTTOPLEFT, HTTOPRIGHT, HTBOTTOMLEFT, HTBOTTOMRIGHT,
                                        HTCLIENT, HTCLIENT,  HTCLIENT};
    return (args->hit < 13u) ? s_codes[args->hit] : HTCLIENT;
}

// the one-pixel border of the window, colored for `active`. While the window is active and the user shows the accent
// on borders, the border has the system accent. The windows of the system do the same. Else the border has the default
// of the compositor for the state
EMBED_INLINE void system_border_color(const SystemWindowsCtx *args)
{
    COLORREF color = DWMWA_COLOR_DEFAULT;
    DWORD prevalence = 0u;
    DWORD bytes = EMBED_SIZEOF(prevalence);
    if (args->active &&
        (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\DWM", L"ColorPrevalence", RRF_RT_REG_DWORD,
                      EMBED_NULL, &prevalence, &bytes) == ERROR_SUCCESS) &&
        (prevalence != 0u))
    {
        DWORD accent = 0u;
        BOOL opaque = FALSE;
        if (DwmGetColorizationColor(&accent, &opaque) == S_OK)
        {
            // the accent comes as alpha, red, green and blue bytes from the top; a COLORREF holds red in its low byte
            color = RGB((accent >> 16u) & 0xffu, (accent >> 8u) & 0xffu, accent & 0xffu);
        }
    }
    DwmSetWindowAttribute(args->window, DWMWA_BORDER_COLOR, &color, EMBED_SIZEOF(color));
}

// The cursor clipped to the one pixel in the middle of the client of the window, on the screen. The pointer stays
// there, and the motion of the mouse comes as raw input alone
EMBED_INLINE void system_lock_clip(const SystemWindowsCtx *args)
{
    RECT client;
    GetClientRect(args->system_read->window, &client);
    POINT middle = {(client.right - client.left) / 2, (client.bottom - client.top) / 2};
    ClientToScreen(args->system_read->window, &middle);
    const RECT pixel = {middle.x, middle.y, middle.x + 1, middle.y + 1};
    ClipCursor(&pixel);
}

// One raw input of the mouse, read while the window reads raw input. The call gives its motion on as a relative input
// in the counts of the mouse. A pen or a remote session gives a motion as a place on the screen. That motion is no
// relative motion, and the call gives it on as nothing
EMBED_INLINE void system_raw_read(const SystemWindowsCtx *args)
{
    RAWINPUT input;
    UINT bytes = EMBED_SIZEOF(input);
    if (!args->system_read->raw ||
        (GetRawInputData(args->raw, RID_INPUT, &input, &bytes, EMBED_SIZEOF(RAWINPUTHEADER)) == (UINT)-1) ||
        (input.header.dwType != RIM_TYPEMOUSE) || ((input.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0u) ||
        ((input.data.mouse.lLastX == 0) && (input.data.mouse.lLastY == 0)))
    {
        return;
    }
    // a report's counts are a few hundred at most, far inside an int
    EMBED_CALL(args->system_read->events->input, EachInputCfg, .context = args->system_read->context,
               .input = &(Input){
                   .type = INPUT_RELATIVE, .x = (int)input.data.mouse.lLastX, .y = (int)input.data.mouse.lLastY});
}

static LRESULT CALLBACK system_message(HWND window, UINT message, WPARAM pixel_width, LPARAM low)
{
    System *const system = (System *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (system == EMBED_NULL)
    {
        return DefWindowProcW(window, message, pixel_width, low);
    }
    switch (message)
    {
    case WM_SETCURSOR:
        // The window draws its own pointer over all of its pixels. The system shows its own while it moves or sizes
        // the window, and over the frame that it draws for a decorated window
        if (!system->sizing && (!system->decorated || (LOWORD(low) == HTCLIENT)))
        {
            SetCursor(EMBED_NULL);
            return TRUE;
        }
        return DefWindowProcW(window, message, pixel_width, low);
    case WM_ENTERSIZEMOVE:
        // the system takes the pointer for the move or the size: the window's own pointer leaves
        system->sizing = 1;
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context, .input = LEFT_INPUT());
        return DefWindowProcW(window, message, pixel_width, low);
    case WM_EXITSIZEMOVE:
        system->sizing = 0;
        // the drag ends: the client's size now completes the resize that the drag began
        if (system->resized)
        {
            system->resized = 0;
            RECT client;
            GetClientRect(window, &client);
            // the client's sides are not negative
            EMBED_CALL(system->events->sized, EachWidthHeightScaleCfg, .context = system->context,
                       .width = (unsigned int)(client.right - client.left),
                       .height = (unsigned int)(client.bottom - client.top),
                       .scale = EMBED_CALL(system_scale_get, SystemWindowsCtx, .window = window),
                       .frame_ms = system->frame_ms);
        }
        return DefWindowProcW(window, message, pixel_width, low);
    case WM_NCCALCSIZE:
        // a decorated window keeps the client that the system's frame leaves
        if ((pixel_width == 0u) || system->decorated)
        {
            return DefWindowProcW(window, message, pixel_width, low);
        }
        // the client is the whole window; a maximized window's frame is past the monitor's edges, which the client
        // leaves out
        if (IsZoomed(window))
        {
            NCCALCSIZE_PARAMS *const sizes = (NCCALCSIZE_PARAMS *)low;
            const int frame = EMBED_CALL(system_frame_get, SystemWindowsCtx, .window = window);
            sizes->rgrc[0].left += frame;
            sizes->rgrc[0].top += frame;
            sizes->rgrc[0].right -= frame;
            sizes->rgrc[0].bottom -= frame;
        }
        return 0;
    case WM_NCACTIVATE:
        // The window takes or loses the focus. The call colors its border for the state. It also tells the system not
        // to paint its own frame over the client, and -1 in place of the update region does that. A decorated window's
        // frame is the system's, which paints it for the state
        if (system->decorated)
        {
            return DefWindowProcW(window, message, pixel_width, low);
        }
        EMBED_CALL(system_border_color, SystemWindowsCtx, .window = window, .active = pixel_width != 0u);
        return DefWindowProcW(window, message, pixel_width, (LPARAM)-1);
    case WM_NCPAINT:
        // there is no non-client area to paint, but on a decorated window
        return system->decorated ? DefWindowProcW(window, message, pixel_width, low) : 0;
    case WM_NCHITTEST: {
        // the system answers the hits on its own frame, and the window's client is the client alone
        if (system->decorated)
        {
            return DefWindowProcW(window, message, pixel_width, low);
        }
        POINT at = {GET_X_LPARAM(low), GET_Y_LPARAM(low)};
        ScreenToClient(window, &at);
        return EMBED_CALL(system_hit_code, SystemWindowsCtx,
                          .hit = EMBED_CALL(system->events->hit, EachInputCfg, .context = system->context,
                                            .input = MOVED_INPUT(at.x, at.y)));
    }
    case WM_SIZE: {
        // the window goes off the screen or back on it once for each change, not once for each size
        const int minimized = pixel_width == SIZE_MINIMIZED;
        if (minimized != system->minimized)
        {
            system->minimized = minimized;
            EMBED_CALL(system->events->displayed, CallbackCfgEachDisplayedCfg, .context = system->context,
                       .displayed = !minimized);
        }
        if (!minimized)
        {
            // A size during a drag of the edge goes on with the drag's resize. The drag's end completes it. The
            // client's sides, as the message carries them, are not negative
            system->resized = system->resized || system->sizing;
            EMBED_CALL(system->events->sized, EachWidthHeightScaleCfg, .context = system->context,
                       .width = (unsigned int)LOWORD(low), .height = (unsigned int)HIWORD(low),
                       .scale = EMBED_CALL(system_scale_get, SystemWindowsCtx, .window = window),
                       .frame_ms = system->frame_ms, .sizing = system->sizing);
        }
        return 0;
    }
    case WM_SETTINGCHANGE: {
        // The system names the area of a change of its colors ImmersiveColorSet. The light or dark scheme is one
        // such change. Explicit cast reads the message's word as that name, where it gives one
        const wchar_t *const area = (const wchar_t *)low;
        const int colors = (area != EMBED_NULL) && (lstrcmpW(area, L"ImmersiveColorSet") == 0);
        if ((pixel_width == SPI_SETCLIENTAREAANIMATION) || colors)
        {
            system->events->motion(system->context);
        }
        return 0;
    }
    case WM_GETMINMAXINFO: {
        // The least size that a drag gives the window. It is the size that an owned window opened at, else the least
        // of the main window, at the scale of its monitor. A size at a scale is far inside a LONG
        MINMAXINFO *const limits = (MINMAXINFO *)low;
        const int scale = EMBED_CALL(system_scale_get, SystemWindowsCtx, .window = window);
        const int owned = (system != EMBED_NULL) && system->owner;
        limits->ptMinTrackSize.x = owned ? (LONG)system->min_width : (LONG)((POSITION_MIN_WIDTH * scale) / 100);
        limits->ptMinTrackSize.y = owned ? (LONG)system->min_height : (LONG)((POSITION_MIN_HEIGHT * scale) / 100);
        // maximized it fills the part of its monitor the taskbar leaves, its frame past those edges
        MONITORINFO info;
        info.cbSize = EMBED_SIZEOF(info);
        if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info))
        {
            const int frame = EMBED_CALL(system_frame_get, SystemWindowsCtx, .window = window);
            limits->ptMaxPosition.x = (info.rcWork.left - info.rcMonitor.left) - frame;
            limits->ptMaxPosition.y = (info.rcWork.top - info.rcMonitor.top) - frame;
            limits->ptMaxSize.x = (info.rcWork.right - info.rcWork.left) + (2 * frame);
            limits->ptMaxSize.y = (info.rcWork.bottom - info.rcWork.top) + (2 * frame);
            limits->ptMaxTrackSize = limits->ptMaxSize;
        }
        return 0;
    }
    case WM_DPICHANGED: {
        const RECT *const suggested = (const RECT *)low;
        SetWindowPos(window, EMBED_NULL, suggested->left, suggested->top, suggested->right - suggested->left,
                     suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
        system->frame_ms = EMBED_CALL(system_frame_ms_get, SystemWindowsCtx, .window = window);
        return 0;
    }
    case WM_DISPLAYCHANGE:
        system->frame_ms = EMBED_CALL(system_frame_ms_get, SystemWindowsCtx, .window = window);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC context = BeginPaint(window, &paint);
        if ((system->displayed.pixels != EMBED_NULL) &&
            !EMBED_CALL(system_flip, SystemWindowsCtx, .system = system, .raster = &system->displayed,
                        .part = (Rect){0, 0, (int)system->displayed.width, (int)system->displayed.height}))
        {
            EMBED_CALL(system_blit, SystemWindowsCtx, .system = system, .context = context, .from = 0u,
                       .rows = system->displayed.height);
        }
        EndPaint(window, &paint);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_NCMOUSEMOVE: {
        EMBED_CALL(system_leave_watch, SystemWindowsCtx, .system = system, .window = window,
                   .flags = TME_LEAVE | TME_NONCLIENT);
        // The frame is the window's own pixels: its resize edges and the caption the hit test names. A move over them
        // reaches the window as a move at the point of the client. Thus the window sees a pointer that rests on its
        // edge there, and not only inside the edges
        POINT at = {GET_X_LPARAM(low), GET_Y_LPARAM(low)};
        ScreenToClient(window, &at);
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = &(Input){.type = INPUT_MOVED,
                                     .x = at.x,
                                     .y = at.y,
                                     .mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = system)});
        return DefWindowProcW(window, message, pixel_width, low);
    }
    case WM_MOUSELEAVE:
    case WM_NCMOUSELEAVE:
        system->leave_watched = 0;
        EMBED_CALL(system_pointer_leave, SystemWindowsCtx, .system = system, .window = window);
        return 0;
    case WM_MOUSEMOVE:
        EMBED_CALL(system_leave_watch, SystemWindowsCtx, .system = system, .window = window, .flags = TME_LEAVE);
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = &(Input){.type = INPUT_MOVED,
                                     .x = GET_X_LPARAM(low),
                                     .y = GET_Y_LPARAM(low),
                                     .mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = system)});
        return 0;
    case WM_LBUTTONDOWN:
        // a press of a button with the shift key down extends a selection, and the shift key is no tap
        system->mods_alone = 0u;
        SetCapture(window);
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = DOWN_INPUT(GET_X_LPARAM(low), GET_Y_LPARAM(low),
                                       EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = system)));
        return 0;
    case WM_MBUTTONDOWN:
        system->mods_alone = 0u;
        // the capture brings the middle button's release and the moves before it in from outside the window
        SetCapture(window);
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = &(Input){.type = INPUT_DOWN,
                                     .x = GET_X_LPARAM(low),
                                     .y = GET_Y_LPARAM(low),
                                     .button = BUTTON_MIDDLE,
                                     .mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = system)});
        return 0;
    case WM_MBUTTONUP:
        // the capture stays while the left or the right button is still down, for its own release
        if ((pixel_width & (MK_LBUTTON | MK_RBUTTON)) == 0u)
        {
            ReleaseCapture();
        }
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = &(Input){.type = INPUT_UP,
                                     .x = GET_X_LPARAM(low),
                                     .y = GET_Y_LPARAM(low),
                                     .button = BUTTON_MIDDLE,
                                     .mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = system)});
        return 0;
    case WM_RBUTTONDOWN:
        system->mods_alone = 0u;
        // the capture brings the right button's release and the moves before it in from outside the window
        SetCapture(window);
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = &(Input){.type = INPUT_DOWN,
                                     .x = GET_X_LPARAM(low),
                                     .y = GET_Y_LPARAM(low),
                                     .button = BUTTON_RIGHT,
                                     .mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = system)});
        return 0;
    case WM_RBUTTONUP:
        // the capture stays while the left or the middle button is still down, for its own release
        if ((pixel_width & (MK_LBUTTON | MK_MBUTTON)) == 0u)
        {
            ReleaseCapture();
        }
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = &(Input){.type = INPUT_UP,
                                     .x = GET_X_LPARAM(low),
                                     .y = GET_Y_LPARAM(low),
                                     .button = BUTTON_RIGHT,
                                     .mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = system)});
        // a browser on Windows opens a menu when the user lets go of the right button
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = &(Input){.type = INPUT_MENU,
                                     .x = GET_X_LPARAM(low),
                                     .y = GET_Y_LPARAM(low),
                                     .button = BUTTON_RIGHT,
                                     .mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = system)});
        return 0;
    case WM_NCRBUTTONDOWN:
    case WM_NCRBUTTONUP: {
        // the right button on the bar that the system moves the window by belongs to the window. The window takes it
        // at the pixel of the client, as the bar of the page takes it. The system opens no window menu of its own there
        if (pixel_width != HTCAPTION)
        {
            return DefWindowProcW(window, message, pixel_width, low);
        }
        POINT at = {GET_X_LPARAM(low), GET_Y_LPARAM(low)};
        ScreenToClient(window, &at);
        // the release comes as the release of the right button, then as the menu, as on the client
        Input pressed = {.type = (message == WM_NCRBUTTONDOWN) ? INPUT_DOWN : INPUT_UP,
                         .x = at.x,
                         .y = at.y,
                         .button = BUTTON_RIGHT,
                         .mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = system)};
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context, .input = &pressed);
        if (message == WM_NCRBUTTONUP)
        {
            pressed.type = INPUT_MENU;
            EMBED_CALL(system->events->input, EachInputCfg, .context = system->context, .input = &pressed);
        }
        return 0;
    }
    case WM_LBUTTONUP:
        // the capture stays while the middle or the right button is still down, for its own release
        if ((pixel_width & (MK_MBUTTON | MK_RBUTTON)) == 0u)
        {
            ReleaseCapture();
        }
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = &(Input){.type = INPUT_UP,
                                     .x = GET_X_LPARAM(low),
                                     .y = GET_Y_LPARAM(low),
                                     .mods = EMBED_CALL(system_mods, SystemWindowsCtx, .system_read = system)});
        return 0;
    case WM_SETFOCUS:
        system->mods = system_mods_of_keyboard();
        // the system frees a clipped cursor when the window loses the focus, and the call clips a locked pointer again
        if (system->locked)
        {
            EMBED_CALL(system_lock_clip, SystemWindowsCtx, .system_read = system);
        }
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = &(Input){.type = INPUT_FOCUS});
        return 0;
    case WM_KILLFOCUS:
        system->mods_alone = 0u;
        system->mods = 0u;
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = &(Input){.type = INPUT_BLUR});
        return 0;
    case WM_INPUT:
        // a raw input of the HID is a pad's, and any other is the mouse's
        if (!EMBED_CALL(windows_pads_read, WindowsPadsCfg, .raw = (HRAWINPUT)low))
        {
            EMBED_CALL(system_raw_read, SystemWindowsCtx, .system_read = system, .raw = (HRAWINPUT)low);
        }
        return DefWindowProcW(window, message, pixel_width, low);
    case WM_INPUT_DEVICE_CHANGE:
        EMBED_CALL(windows_pads_changed, WindowsPadsCfg, .change = pixel_width, .device = (HANDLE)low);
        return 0;
    case WM_TIMER:
        if (pixel_width != WINDOWS_PADS_TIMER)
        {
            return DefWindowProcW(window, message, pixel_width, low);
        }
        EMBED_CALL(windows_pads_polled, WindowsPadsCfg, .window = window);
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
        // Alt+F4 belongs to the system, as a browser leaves it to the system. The system closes the window as it closes
        // any window, and the call gives it to no part of the window
        if ((message == WM_SYSKEYDOWN) && (pixel_width == VK_F4))
        {
            return DefWindowProcW(window, message, pixel_width, low);
        }
        // Bit 30 of the message is the state of the key before it. A key down already is a press that the system
        // sends again. Explicit cast reads the bits of the message with no sign
        EMBED_CALL(system_key_moved, SystemWindowsCtx, .system = system, .key = pixel_width, .down = 1,
                   .repeat = ((((unsigned long long)low) >> 30u) & 1ULL) != 0ULL);
        if (!EMBED_CALL(system_modifier_key, SystemWindowsCtx, .system = system, .key = pixel_width, .down = 1))
        {
            // a key that is no modifier ends the tap of a modifier
            system->mods_alone = 0u;
            // Bit 30 of the message is the key's state before it: 1 where the system repeats a key that stays down.
            // Explicit cast reads the bits of the message as unsigned
            EMBED_CALL(system_key_press, SystemWindowsCtx, .system = system, .key = pixel_width,
                       .repeated = (((unsigned long long)low >> 30u) & 1ULL) != 0ULL);
        }
        return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP:
        (void)EMBED_CALL(system_modifier_key, SystemWindowsCtx, .system = system, .key = pixel_width, .down = 0);
        EMBED_CALL(system_key_moved, SystemWindowsCtx, .system = system, .key = pixel_width, .down = 0);
        return 0;
    case WM_CHAR:
        EMBED_CALL(system_char_type, SystemWindowsCtx, .system = system, .unit = pixel_width);
        return 0;
    case WM_MOUSEWHEEL: {
        // a turn of the wheel with the shift key down scrolls, and the shift key is no tap
        system->mods_alone = 0u;
        POINT at = {GET_X_LPARAM(low), GET_Y_LPARAM(low)};
        ScreenToClient(window, &at);
        // A notch is WHEEL_DELTA, positive away from the user, which scrolls up. A touchpad and a free wheel send
        // parts of a notch. The rest keeps the sum of the parts, and a whole notch counts its rows
        const int down = -GET_WHEEL_DELTA_WPARAM(pixel_width);
        system->wheel_rest += down;
        const int notches = system->wheel_rest / WHEEL_DELTA;
        system->wheel_rest -= notches * WHEEL_DELTA;
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = WHEEL_INPUT(at.x, at.y, notches * WHEEL_ROWS, down, 0));
        return 0;
    }
    case WM_MOUSEHWHEEL: {
        system->mods_alone = 0u;
        POINT at = {GET_X_LPARAM(low), GET_Y_LPARAM(low)};
        ScreenToClient(window, &at);
        // the sideways wheel, positive to the right; it turns no rows
        EMBED_CALL(system->events->input, EachInputCfg, .context = system->context,
                   .input = WHEEL_INPUT(at.x, at.y, 0, 0, GET_WHEEL_DELTA_WPARAM(pixel_width)));
        return 0;
    }
    case WAKE_MESSAGE:
        // the word goes back first, and thus a wake that comes while this one runs goes into the queue
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &system->wake_posted, .value = 0u);
        system->events->woken(system->context);
        return 0;
    case WM_CLOSE:
        system->events->closing(system->context);
        return 0;
    case WM_DESTROY:
        system->closed = 1;
        // the loop belongs to the owner: when an owned window goes, the loop continues
        if (!system->owner)
        {
            PostQuitMessage(0);
        }
        return 0;
    default:
        return DefWindowProcW(window, message, pixel_width, low);
    }
}

// each monitor's area put after those seen, the main one first
static BOOL CALLBACK system_monitor_visit(HMONITOR monitor, HDC context, LPRECT rect, LPARAM data)
{
    (void)context;
    (void)rect;
    const SystemAreasCfg *const asked = (const SystemAreasCfg *)data;
    WindowArea *const areas = asked->areas;
    unsigned int *const count = asked->count_out;
    MONITORINFO info;
    info.cbSize = EMBED_SIZEOF(info);
    if (!GetMonitorInfoW(monitor, &info) || (count[0] >= asked->max))
    {
        return TRUE;
    }
    // a monitor's area is the part the taskbar leaves: a window fitted to it has its foot in view; its sides are
    // not negative
    const WindowArea area = {info.rcWork.left, info.rcWork.top, (unsigned int)(info.rcWork.right - info.rcWork.left),
                             (unsigned int)(info.rcWork.bottom - info.rcWork.top)};
    if ((info.dwFlags & MONITORINFOF_PRIMARY) && (count[0] > 0u))
    {
        areas[count[0]] = areas[0];
        areas[0] = area;
    }
    else
    {
        areas[count[0]] = area;
    }
    count[0] += 1u;
    return TRUE;
}

// the monitor's whole size saved in the two words passed on, where it has more pixels than those seen
static BOOL CALLBACK system_monitor_measure(HMONITOR monitor, HDC context, LPRECT rect, LPARAM data)
{
    (void)context;
    (void)rect;
    unsigned int *const max = (unsigned int *)data;
    MONITORINFO info;
    info.cbSize = EMBED_SIZEOF(info);
    if (GetMonitorInfoW(monitor, &info))
    {
        // a monitor's sides are not negative
        const unsigned int width = (unsigned int)(info.rcMonitor.right - info.rcMonitor.left);
        const unsigned int height = (unsigned int)(info.rcMonitor.bottom - info.rcMonitor.top);
        if (((unsigned long long)width * height) > ((unsigned long long)max[0] * max[1]))
        {
            max[0] = width;
            max[1] = height;
        }
    }
    return TRUE;
}

void system_display_max(const SystemWidthCfg *args)
{
    // the first request of the program to the system: its true pixels, and not the scaled pixels
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    unsigned int *width = args->width;
    unsigned int *height = args->height;
    unsigned int max[2] = {0u, 0u};
    EnumDisplayMonitors(EMBED_NULL, EMBED_NULL, system_monitor_measure, (LPARAM)max);
    *width = max[0];
    *height = max[1];
}

unsigned int platform_system_areas(const SystemAreasCfg *args)
{
    unsigned int count = 0u;
    const SystemAreasCfg counted = {args->areas, args->max, &count};
    EnumDisplayMonitors(EMBED_NULL, EMBED_NULL, system_monitor_visit, (LPARAM)&counted);
    return count;
}

// a window made at `place` under `owner`, or under none for a window of its own. The call makes its record with it and
// leaves the window for the caller to show. The return is the record, or EMBED_NULL with the reason given
static System *system_window_init(const SystemWindowsCtx *args)
{
    const SystemEvents *events = args->events;
    void *context = args->context_bytess;
    System *system = EMBED_NULL;
    for (unsigned int at = 0u; (at < SYSTEM_WINDOWS) && (system == EMBED_NULL); at += 1u)
    {
        system = s_systems[at].taken ? EMBED_NULL : &s_systems[at];
    }
    if (system == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("window.all-open"));
        return EMBED_NULL;
    }
    memor.set(&(MemoriaCfg){.dst = system, .val = 0, .bytes = EMBED_SIZEOF(*system)});
    system->taken = 1;
    system->events = events;
    system->context = context;
    WNDCLASSEXW class_of;
    memor.set(&(MemoriaCfg){.dst = &class_of, .val = 0, .bytes = EMBED_SIZEOF(class_of)});
    class_of.cbSize = EMBED_SIZEOF(class_of);
    class_of.style = CS_HREDRAW | CS_VREDRAW;
    class_of.lpfnWndProc = system_message;
    class_of.hInstance = GetModuleHandleW(EMBED_NULL);
    class_of.hCursor = LoadCursorW(EMBED_NULL, IDC_ARROW);
    class_of.lpszClassName = s_class;
    if ((RegisterClassExW(&class_of) == 0) && (GetLastError() != ERROR_CLASS_ALREADY_EXISTS))
    {
        system->taken = 0;
        mmgr_line_put(args->err_msg, command_line_message("window.class-not-registered"));
        return EMBED_NULL;
    }
    wchar_t width_title[NAME_MAX_LEN];
    const int wrote = MultiByteToWideChar(CP_UTF8, 0, args->title, -1, width_title, NAME_MAX_LEN);
    if (wrote <= 0)
    {
        width_title[0] = L'\0';
    }
    // the place's sides are far inside what an int represents
    system->window = CreateWindowExW(0, s_class, width_title,
                                     WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU,
                                     args->place->x, args->place->y, (int)args->place->width, (int)args->place->height,
                                     args->owner, EMBED_NULL, class_of.hInstance, EMBED_NULL);
    if (system->window == EMBED_NULL)
    {
        system->taken = 0;
        mmgr_line_put(args->err_msg, command_line_message("window.not-created"));
        return EMBED_NULL;
    }
    SetWindowLongPtrW(system->window, GWLP_USERDATA, (LONG_PTR)system);
    system->frame_ms = EMBED_CALL(system_frame_ms_get, SystemWindowsCtx, .window = system->window);
    // the window takes up the change of the frame now that the client is the whole window
    SetWindowPos(system->window, EMBED_NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    // the compositor rounds the window's corners and draws its one-pixel border in the system's color
    const DWM_WINDOW_CORNER_PREFERENCE corners = DWMWCP_ROUND;
    DwmSetWindowAttribute(system->window, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, EMBED_SIZEOF(corners));
    // The window has no pixels of its own until its first frame, and the system fills such a window with white. The
    // compositor keeps the window out of sight until that frame shows
    const BOOL cloak = TRUE;
    system->cloaked = SUCCEEDED(DwmSetWindowAttribute(system->window, DWMWA_CLOAK, &cloak, EMBED_SIZEOF(cloak)));
    return system;
}

// the window put in sight after its first frame shows in it
static void system_uncloaked(System *system)
{
    if (system->cloaked)
    {
        const BOOL cloak = FALSE;
        DwmSetWindowAttribute(system->window, DWMWA_CLOAK, &cloak, EMBED_SIZEOF(cloak));
        system->cloaked = 0;
    }
}

System *system_open(const SystemPositionTitleCfg *args)
{
    System *const system = EMBED_CALL(system_window_init, SystemWindowsCtx, .owner = EMBED_NULL, .place = args->place,
                                      .title = args->title, .events = args->events, .context_bytess = args->context,
                                      .err_msg = args->err_msg);
    if (system == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    ShowWindow(system->window, args->place->maximized ? SW_SHOWMAXIMIZED : SW_SHOW);
    return system;
}

System *system_owner_open(const SystemPositionTitleCfg *args)
{
    System *const system = EMBED_CALL(system_window_init, SystemWindowsCtx, .owner = args->owner->window,
                                      .place = args->place, .title = args->title, .events = args->events,
                                      .context_bytess = args->context, .err_msg = args->err_msg);
    if (system == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    system->owner = 1;
    // a drag makes an owned window no smaller than it opened, at the size that its owner asked for. The sides of a
    // place are far inside what an int represents
    system->min_width = (int)args->place->width;
    system->min_height = (int)args->place->height;
    ShowWindow(system->window, SW_SHOW);
    // A modal window disables its owner. Thus the system refuses the owner's input until the modal window closes
    if (args->modal)
    {
        system->modal_owner = args->owner->window;
        EnableWindow(system->modal_owner, FALSE);
    }
    return system;
}

// one message dispatched. A key pressed with control or alt down in its window is a key and not text. The call does
// not translate it to a character. The character that a key makes goes into the queue behind the messages that
// came already. That place would put it after the release of the modifiers
EMBED_INLINE void system_message_alloc(const SystemWindowsCtx *args)
{
    const System *const system = (args->message->hwnd != EMBED_NULL)
                                     ? (const System *)GetWindowLongPtrW(args->message->hwnd, GWLP_USERDATA)
                                     : EMBED_NULL;
    const int keyed = (args->message->message == WM_KEYDOWN) || (args->message->message == WM_KEYUP) ||
                      (args->message->message == WM_SYSKEYDOWN) || (args->message->message == WM_SYSKEYUP);
    if (!keyed || (system == EMBED_NULL) || ((system->mods & (MOD_CONTROL | MOD_ALT)) == 0u))
    {
        TranslateMessage(args->message);
    }
    DispatchMessageW(args->message);
}

void system_run(const SystemCfg *args)
{
    MSG message;
    while (!args->system->closed && (GetMessageW(&message, EMBED_NULL, 0u, 0u) > 0))
    {
        // The system gives a posted message before the input that waits. A window that draws at each wake can get its
        // next wake before the draw ends, and its input would then never come. Thus the input goes before the wake
        MSG input;
        while ((message.message == WAKE_MESSAGE) && !args->system->closed &&
               PeekMessageW(&input, EMBED_NULL, 0u, 0u, PM_REMOVE | PM_QS_INPUT))
        {
            EMBED_CALL(system_message_alloc, SystemWindowsCtx, .message = &input);
        }
        EMBED_CALL(system_message_alloc, SystemWindowsCtx, .message = &message);
    }
}

void system_pumped(const SystemCfg *args)
{
    MSG message;
    while (!args->system->closed && PeekMessageW(&message, EMBED_NULL, 0u, 0u, PM_REMOVE))
    {
        EMBED_CALL(system_message_alloc, SystemWindowsCtx, .message = &message);
    }
}

void *system_native(const SystemPositionCfg *args)
{
    return (void *)args->system_read->window;
}

// an input of a pad given to the window `context` as its other inputs go
static void system_pad_input(void *context, const Input *input)
{
    const System *const system = (const System *)context;
    EMBED_CALL(system->events->input, EachInputCfg, .context = system->context, .input = input);
}

int system_pads(const SystemPadsCfg *args)
{
    if (!args->on)
    {
        EMBED_CALL(windows_pads_off, WindowsPadsCfg, .window = args->system->window);
        return 0;
    }
    return EMBED_CALL(windows_pads_on, WindowsPadsCfg, .window = args->system->window, .each = system_pad_input,
                      .context = args->system, .pads = args);
}

void system_close(const SystemCfg *args)
{
    EMBED_CALL(windows_pads_off, WindowsPadsCfg, .window = args->system->window);
    EMBED_CALL(system_device_release, SystemWindowsCtx, .device = &args->system->device);
    // The owner of a modal window takes input again before the modal window goes. Thus the system gives it the focus
    if (args->system->modal_owner != EMBED_NULL)
    {
        EnableWindow(args->system->modal_owner, TRUE);
        args->system->modal_owner = EMBED_NULL;
    }
    if (args->system->window != EMBED_NULL)
    {
        DestroyWindow(args->system->window);
        args->system->window = EMBED_NULL;
    }
    args->system->closed = 1;
}

void system_free(const SystemCfg *args)
{
    args->system->taken = 0;
}

void system_present(const SystemRasterCfg *args)
{
    args->system->displayed = *args->raster;
    if (!EMBED_CALL(system_flip, SystemWindowsCtx, .system = args->system, .raster = args->raster,
                    .part = (Rect){0, 0, (int)args->raster->width, (int)args->raster->height}))
    {
        HDC context = GetDC(args->system->window);
        EMBED_CALL(system_blit, SystemWindowsCtx, .system = args->system, .context = context, .from = 0u,
                   .rows = args->raster->height);
        ReleaseDC(args->system->window, context);
    }
    system_uncloaked(args->system);
}

void system_present_part(const SystemRasterCfg *args)
{
    args->system->displayed = *args->raster;
    // the device copies and presents the part alone, and the system's drawing calls write the part where it cannot
    if (EMBED_CALL(system_flip, SystemWindowsCtx, .system = args->system, .raster = args->raster, .part = args->part))
    {
        system_uncloaked(args->system);
        return;
    }
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = args->part) && (args->part.y >= 0))
    {
        // The damage blits alone: its rows, and in them its columns. Its rows are not negative where it is not empty.
        // A damage that starts left of the raster blits its rows whole
        const int inside = args->part.x >= 0;
        HDC context = GetDC(args->system->window);
        EMBED_CALL(system_blit, SystemWindowsCtx, .system = args->system, .context = context,
                   .from = (unsigned int)args->part.y, .rows = (unsigned int)args->part.height,
                   .left = inside ? (unsigned int)args->part.x : 0u,
                   .columns = inside ? (unsigned int)args->part.width : 0u);
        ReleaseDC(args->system->window, context);
    }
}

void system_wake(const SystemCfg *args)
{
    // one wake at most is in the queue. More would each run in turn, long after the moment that asked for them
    embed_atomic_word_value none = 0u;
    if ((args->system->window != EMBED_NULL) &&
        EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &args->system->wake_posted,
                   .expected = &none, .value = 1u) &&
        !PostMessageW(args->system->window, WAKE_MESSAGE, 0u, 0))
    {
        // a full queue takes no message, and the next wake tries again
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &args->system->wake_posted,
                   .value = 0u);
    }
}

// The timer each thread waits for the refresh on. A timer of high resolution ends at its time, and not at the next step
// of the system timer. The thread keeps its timer until the process ends
static _Thread_local HANDLE t_refresh_timer;

int system_refresh_wait(void)
{
    // The compositor gives the time of the last blank and the refresh's period, also while it composes nothing. The
    // next blank after now is a whole count of periods after the last. DwmFlush returns at once where the compositor
    // has nothing to compose. It is the wait only where the compositor's times or the timer are not available
    DWM_TIMING_INFO timing;
    memor.set(&(MemoriaCfg){.dst = &timing, .val = 0, .bytes = EMBED_SIZEOF(timing)});
    timing.cbSize = EMBED_SIZEOF(timing);
    LARGE_INTEGER now;
    LARGE_INTEGER frequency;
    if (t_refresh_timer == EMBED_NULL)
    {
        t_refresh_timer = CreateWaitableTimerExW(EMBED_NULL, EMBED_NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                                 TIMER_MODIFY_STATE | SYNCHRONIZE);
    }
    if ((t_refresh_timer == EMBED_NULL) || FAILED(DwmGetCompositionTimingInfo(EMBED_NULL, &timing)) ||
        (timing.qpcRefreshPeriod == 0ULL) || !QueryPerformanceCounter(&now) || !QueryPerformanceFrequency(&frequency))
    {
        return DwmFlush() == S_OK;
    }
    // the counter's values are not negative
    const ULONGLONG at = (ULONGLONG)now.QuadPart;
    const ULONGLONG period = timing.qpcRefreshPeriod;
    const ULONGLONG next = (at < timing.qpcVBlank)
                               ? timing.qpcVBlank
                               : timing.qpcVBlank + ((((at - timing.qpcVBlank) / period) + 1ULL) * period);
    // The wait is in units of 100 ns, and negative for a time from now. It is less than one period, far inside a
    // LONGLONG
    LARGE_INTEGER due;
    due.QuadPart = -(LONGLONG)(((next - at) * 10000000ULL) / (ULONGLONG)frequency.QuadPart);
    return SetWaitableTimerEx(t_refresh_timer, &due, 0, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u) &&
           (WaitForSingleObject(t_refresh_timer, INFINITE) == WAIT_OBJECT_0);
}

// an icon made from the pixels of `raster` with their alpha: a 32-bit section that holds a copy of the pixels, and an
// empty mask
EMBED_INLINE HICON system_icon_init(const SystemWindowsCtx *args)
{
    BITMAPV5HEADER header;
    memor.set(&(MemoriaCfg){.dst = &header, .val = 0, .bytes = EMBED_SIZEOF(header)});
    header.bV5Size = EMBED_SIZEOF(header);
    // a raster's sides are far inside what a LONG represents; a negative height positions the rows top down
    header.bV5Width = (LONG)args->raster->width;
    header.bV5Height = -(LONG)args->raster->height;
    header.bV5Planes = 1;
    header.bV5BitCount = 32;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00ff0000u;
    header.bV5GreenMask = 0x0000ff00u;
    header.bV5BlueMask = 0x000000ffu;
    header.bV5AlphaMask = 0xff000000u;
    void *bits = EMBED_NULL;
    HBITMAP color = CreateDIBSection(EMBED_NULL, (const BITMAPINFO *)&header, DIB_RGB_COLORS, &bits, EMBED_NULL, 0u);
    if ((color == EMBED_NULL) || (bits == EMBED_NULL))
    {
        return EMBED_NULL;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = bits,
                      .src = args->raster->pixels,
                      .bytes = (unsigned long long)args->raster->width * args->raster->height * EMBED_SIZEOF(Color)});
    HBITMAP mask = CreateBitmap((int)args->raster->width, (int)args->raster->height, 1u, 1u, EMBED_NULL);
    ICONINFO info;
    info.fIcon = TRUE;
    info.xHotspot = 0u;
    info.yHotspot = 0u;
    info.hbmMask = mask;
    info.hbmColor = color;
    HICON icon = CreateIconIndirect(&info);
    DeleteObject(color);
    if (mask != EMBED_NULL)
    {
        DeleteObject(mask);
    }
    return icon;
}

void system_icon(const SystemTitleIconCfg *args)
{
    if (args->system->window == EMBED_NULL)
    {
        return;
    }
    HICON title = EMBED_CALL(system_icon_init, SystemWindowsCtx, .raster = args->title_icon);
    HICON taskbar = EMBED_CALL(system_icon_init, SystemWindowsCtx, .raster = args->taskbar_icon);
    if (title != EMBED_NULL)
    {
        SendMessageW(args->system->window, WM_SETICON, ICON_SMALL, (LPARAM)title);
    }
    if (taskbar != EMBED_NULL)
    {
        SendMessageW(args->system->window, WM_SETICON, ICON_BIG, (LPARAM)taskbar);
    }
}

// a monitor that the system lists, put on the list in the system's order
static BOOL CALLBACK system_monitor_listed(HMONITOR monitor, HDC context, LPRECT rect, LPARAM data)
{
    (void)context;
    (void)rect;
    SystemMonitorList *const list = (SystemMonitorList *)data;
    if (list->count < MONITORS)
    {
        list->monitors[list->count] = monitor;
        list->count += 1u;
    }
    return TRUE;
}

// The window moved to the monitor after its own in the system's order, the first after the last. Its normal place keeps
// its offset in the monitor's work area and its size, each cut to the next area. A window that fills its monitor keeps
// that state, and the system fills the next monitor with it
static void system_display_next(const SystemWindowsCtx *args)
{
    SystemMonitorList list = {{EMBED_NULL}, 0u};
    EnumDisplayMonitors(EMBED_NULL, EMBED_NULL, system_monitor_listed, (LPARAM)&list);
    const HMONITOR own = MonitorFromWindow(args->window, MONITOR_DEFAULTTONEAREST);
    unsigned int at = 0u;
    while ((at < list.count) && (list.monitors[at] != own))
    {
        at += 1u;
    }
    if ((list.count < 2u) || (at == list.count))
    {
        return;
    }
    MONITORINFO from;
    MONITORINFO to;
    from.cbSize = EMBED_SIZEOF(from);
    to.cbSize = EMBED_SIZEOF(to);
    if (!GetMonitorInfoW(own, &from) || !GetMonitorInfoW(list.monitors[(at + 1u) % list.count], &to))
    {
        return;
    }
    WINDOWPLACEMENT placement;
    placement.length = EMBED_SIZEOF(placement);
    if (!GetWindowPlacement(args->window, &placement))
    {
        return;
    }
    // The normal place is in workspace coordinates. They differ from the screen's by one shift for all monitors. Thus
    // an offset between two areas is the same in both
    RECT *const place = &placement.rcNormalPosition;
    const LONG area_width = to.rcWork.right - to.rcWork.left;
    const LONG area_height = to.rcWork.bottom - to.rcWork.top;
    const LONG width = ((place->right - place->left) < area_width) ? (place->right - place->left) : area_width;
    const LONG height = ((place->bottom - place->top) < area_height) ? (place->bottom - place->top) : area_height;
    LONG left = to.rcWork.left + (place->left - from.rcWork.left);
    LONG top = to.rcWork.top + (place->top - from.rcWork.top);
    left = (left < to.rcWork.left) ? to.rcWork.left : left;
    top = (top < to.rcWork.top) ? to.rcWork.top : top;
    left = ((left + width) > to.rcWork.right) ? (to.rcWork.right - width) : left;
    top = ((top + height) > to.rcWork.bottom) ? (to.rcWork.bottom - height) : top;
    const RECT moved = {left, top, left + width, top + height};
    *place = moved;
    // a minimized window comes back as it was before on the next monitor
    placement.showCmd = (placement.showCmd == SW_SHOWMAXIMIZED) ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
    if (placement.showCmd == SW_SHOWMAXIMIZED)
    {
        // the system fills the monitor that the normal place is on, once the window leaves the filled state
        ShowWindow(args->window, SW_RESTORE);
    }
    SetWindowPlacement(args->window, &placement);
}

void system_act(const SystemCfg *args)
{
    if (args->act == ACT_DISPLAY_NEXT)
    {
        EMBED_CALL(system_display_next, SystemWindowsCtx, .window = args->system->window);
        return;
    }
    if (args->act == ACT_MINIMIZE)
    {
        ShowWindow(args->system->window, SW_MINIMIZE);
    }
    else if (args->act == ACT_MAXIMIZE)
    {
        ShowWindow(args->system->window, IsZoomed(args->system->window) ? SW_RESTORE : SW_MAXIMIZE);
    }
    else if ((args->act == ACT_RAW_ON) || (args->act == ACT_RAW_OFF))
    {
        // the mouse's raw input to this window while it has the focus, or to no window
        const int on = args->act == ACT_RAW_ON;
        RAWINPUTDEVICE device = {0x01u, 0x02u, on ? 0u : RIDEV_REMOVE, on ? args->system->window : EMBED_NULL};
        args->system->raw = on && RegisterRawInputDevices(&device, 1u, EMBED_SIZEOF(device));
    }
    else if (args->act == ACT_LOCK_ON)
    {
        args->system->locked = 1;
        EMBED_CALL(system_lock_clip, SystemWindowsCtx, .system_read = args->system);
    }
    else if (args->act == ACT_LOCK_OFF)
    {
        args->system->locked = 0;
        ClipCursor(EMBED_NULL);
    }
    else if ((args->act == ACT_DECORATED) || (args->act == ACT_UNDECORATED))
    {
        // The style of an overlapped window gives the caption and the frame, and the popup's style takes them off. The
        // window keeps its state: on the screen, over its whole monitor, or off the screen. The frame's change then
        // sizes the client again
        args->system->decorated = args->act == ACT_DECORATED;
        const LONG_PTR kept =
            GetWindowLongPtrW(args->system->window, GWL_STYLE) & (LONG_PTR)(WS_VISIBLE | WS_MAXIMIZE | WS_MINIMIZE);
        const LONG_PTR style =
            args->system->decorated
                ? (LONG_PTR)WS_OVERLAPPEDWINDOW
                : (LONG_PTR)(WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
        SetWindowLongPtrW(args->system->window, GWL_STYLE, style | kept);
        SetWindowPos(args->system->window, EMBED_NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    else
    {
        PostMessageW(args->system->window, WM_CLOSE, 0u, 0);
    }
}

void system_on_position(const SystemPositionCfg *args)
{
    WINDOWPLACEMENT placement;
    placement.length = EMBED_SIZEOF(placement);
    GetWindowPlacement(args->system_read->window, &placement);
    const RECT *const rect = &placement.rcNormalPosition;
    args->position_out->x = rect->left;
    args->position_out->y = rect->top;
    // a window's sides are not negative
    args->position_out->width = (unsigned int)(rect->right - rect->left);
    args->position_out->height = (unsigned int)(rect->bottom - rect->top);
    args->position_out->maximized = (placement.showCmd == SW_SHOWMAXIMIZED) ? 1 : 0;
}

int system_motion_reduce(const SystemPositionCfg *args)
{
    (void)args;
    BOOL animates = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0u, &animates, 0u) && !animates;
}

int system_scheme_light(const SystemPositionCfg *args)
{
    (void)args;
    DWORD light = 0u;
    DWORD size = EMBED_SIZEOF(light);
    const LSTATUS read =
        RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, EMBED_NULL, &light, &size);
    return (read == ERROR_SUCCESS) && (light != 0u);
}

int platform_system_scale(const SystemPositionCfg *args)
{
    return EMBED_CALL(system_scale_get, SystemWindowsCtx, .window = args->system_read->window);
}

// A pointer's own surface: a WS_EX_LAYERED window over every window, and it takes no input. The memory context has
// its picture's bitmap, a top-down 32-bit bitmap of the largest picture. It keeps the bitmap that the context had
// first. The record also has the picture's bits and size, whether the surface shows, and whether it failed to open
typedef struct
{
    HWND window;
    HDC context;
    HBITMAP picture;
    HGDIOBJ first;
    void *bits;
    SIZE size;
    int shown;
    int refused;
} SystemPointer;
static SystemPointer s_pointers[SYSTEM_POINTERS];
static const wchar_t s_pointer_class[] = L"orior_pointer";

// A pointer's window answers each hit test as clear, and thus a press goes to the window under it. It refuses each
// close message, as any process can send one. This process alone ends the window, with DestroyWindow
static LRESULT CALLBACK system_pointer_message(HWND window, UINT message, WPARAM word, LPARAM low)
{
    if (message == WM_NCHITTEST)
    {
        return HTTRANSPARENT;
    }
    if (message == WM_CLOSE)
    {
        return 0;
    }
    return DefWindowProcW(window, message, word, low);
}

// Every part of the surface `pointer` let go, and the record left empty with its refusal kept
static void system_pointer_release(SystemPointer *pointer)
{
    if ((pointer->context != EMBED_NULL) && (pointer->first != EMBED_NULL))
    {
        SelectObject(pointer->context, pointer->first);
    }
    if (pointer->picture != EMBED_NULL)
    {
        DeleteObject(pointer->picture);
    }
    if (pointer->context != EMBED_NULL)
    {
        DeleteDC(pointer->context);
    }
    if (pointer->window != EMBED_NULL)
    {
        DestroyWindow(pointer->window);
    }
    const int refused = pointer->refused;
    memor.set(&(MemoriaCfg){.dst = pointer, .val = 0, .bytes = EMBED_SIZEOF(*pointer)});
    pointer->refused = refused;
}

// The surface `pointer` opened: the class the surfaces share, its window, its bitmap and the context that holds the
// bitmap. A part that the system refuses lets every part go, and the call does not open the surface again
static void system_pointer_open(SystemPointer *pointer)
{
    WNDCLASSEXW class_of;
    memor.set(&(MemoriaCfg){.dst = &class_of, .val = 0, .bytes = EMBED_SIZEOF(class_of)});
    class_of.cbSize = EMBED_SIZEOF(class_of);
    class_of.lpfnWndProc = system_pointer_message;
    class_of.hInstance = GetModuleHandleW(EMBED_NULL);
    class_of.lpszClassName = s_pointer_class;
    if ((RegisterClassExW(&class_of) == 0) && (GetLastError() != ERROR_CLASS_ALREADY_EXISTS))
    {
        pointer->refused = 1;
        return;
    }
    pointer->window = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, s_pointer_class, L"",
        WS_POPUP, 0, 0, 1, 1, EMBED_NULL, EMBED_NULL, class_of.hInstance, EMBED_NULL);
    BITMAPINFO header;
    memor.set(&(MemoriaCfg){.dst = &header, .val = 0, .bytes = EMBED_SIZEOF(header)});
    header.bmiHeader.biSize = EMBED_SIZEOF(header.bmiHeader);
    header.bmiHeader.biWidth = (LONG)POINTER_PIXELS_MAX;
    // a negative height puts the rows top down
    header.bmiHeader.biHeight = -(LONG)POINTER_PIXELS_MAX;
    header.bmiHeader.biPlanes = 1;
    header.bmiHeader.biBitCount = 32;
    header.bmiHeader.biCompression = BI_RGB;
    pointer->context = CreateCompatibleDC(EMBED_NULL);
    pointer->picture = CreateDIBSection(EMBED_NULL, &header, DIB_RGB_COLORS, &pointer->bits, EMBED_NULL, 0u);
    if ((pointer->window == EMBED_NULL) || (pointer->context == EMBED_NULL) || (pointer->picture == EMBED_NULL) ||
        (pointer->bits == EMBED_NULL))
    {
        system_pointer_release(pointer);
        pointer->refused = 1;
        return;
    }
    pointer->first = SelectObject(pointer->context, pointer->picture);
}

void system_pointer_put(const SystemPointerCfg *args)
{
    if (args->at >= SYSTEM_POINTERS)
    {
        return;
    }
    SystemPointer *const pointer = &s_pointers[args->at];
    if ((pointer->window == EMBED_NULL) && !pointer->refused)
    {
        system_pointer_open(pointer);
    }
    if (pointer->window == EMBED_NULL)
    {
        return;
    }
    if (!args->shown)
    {
        if (pointer->shown)
        {
            ShowWindow(pointer->window, SW_HIDE);
            pointer->shown = 0;
        }
        return;
    }
    const int pictured =
        (args->picture != EMBED_NULL) && (args->width <= POINTER_PIXELS_MAX) && (args->height <= POINTER_PIXELS_MAX);
    if (pictured)
    {
        for (unsigned int row = 0u; row < args->height; row += 1u)
        {
            memor.cpy(&(MemoriaCfg){.dst = (Color *)pointer->bits + ((unsigned long long)row * POINTER_PIXELS_MAX),
                                    .src = args->picture + ((unsigned long long)row * args->width),
                                    .bytes = (unsigned long long)args->width * EMBED_SIZEOF(Color)});
        }
        // a picture's sides are a few dozen pixels, far inside a LONG
        pointer->size = (SIZE){(LONG)args->width, (LONG)args->height};
    }
    POINT at = {args->x, args->y};
    if (args->system_read != EMBED_NULL)
    {
        ClientToScreen(args->system_read->window, &at);
    }
    // A new picture goes with its place. A move alone moves the window, and the bits the compositor holds stay
    if (pictured)
    {
        POINT origin = {0, 0};
        BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(pointer->window, EMBED_NULL, &at, &pointer->size, pointer->context, &origin, 0u, &blend,
                            ULW_ALPHA);
    }
    else
    {
        UpdateLayeredWindow(pointer->window, EMBED_NULL, &at, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, EMBED_NULL, 0u);
    }
    if (!pointer->shown)
    {
        SetWindowPos(pointer->window, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        pointer->shown = 1;
    }
}

void system_pointer_close(const SystemPointerCfg *args)
{
    (void)args;
    for (unsigned int at = 0u; at < SYSTEM_POINTERS; at += 1u)
    {
        system_pointer_release(&s_pointers[at]);
    }
}

#endif
