//
// Created by phosg on 11/10/2021.
//

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT _WIN32_WINNT_WIN10

#include <ctime>
#include <dwmapi.h>
#include <excpt.h>
#include <processthreadsapi.h>
#include <shellapi.h>
#include <sys/time.h>
#include <windows.h>
#include <winsock2.h>

#pragma comment( lib, "Ws2_32.lib" )
#pragma comment( lib, "user32.lib" )
#pragma comment( lib, "dwmapi.dll" )
#pragma comment( lib, "uxtheme.lib" )
#pragma comment( lib, "dbghelp.lib" )

#include "Core/Common.h"
#include "Core/Defines.h"
#include "Core/Log.h"
#include "Core/Macros.h"
#include "Core/Math.h"
#include "Core/Memory.h"
#include "Core/String.h"
#include "Core/Types.h"
#include "Core/Vector.h"

#include "Platform/Platform.h"

#if ZP_DEBUG
#include <dbghelp.h>
#endif // ZP_DEBUG

#define TestFlag( a, f, t, r ) a |= ( ( f ) & ( t ) ) ? ( r ) : 0

using namespace zp;

//
//
//
#define USE_CUSTOM_TOOLBAR_HEADER 0

namespace
{
    const auto kZeroPointClassName = "ZeroPoint::WindowClass";
    const auto kZeroPointSystemTrayClassName = "ZeroPoint::SystemTrayClass";

    enum
    {
        kMaxWindows = 4,
    };

    FixedVector<HWND, kMaxWindows> s_windows {};

    void TrackWindow( const HWND hWnd )
    {
        ZP_ASSERT( s_windows.length() < kMaxWindows );
        s_windows.pushBack( hWnd );
    }

    void UntrackWindow( const HWND hWnd, zp_bool_t andPostQuit = true, zp_int32_t exitCode = 0 )
    {
        s_windows.eraseSwapBack( hWnd );

        // if there are no more windows, quit app
        if( s_windows.isEmpty() && andPostQuit )
        {
            ::PostQuitMessage( exitCode );
        }
    }

    enum
    {
        ZP_WINDOW_CMD = WM_USER,
        ZP_WINDOW_CMD_EXIT,
    };

    LRESULT CALLBACK WindowProc( const HWND hWnd, const UINT uMessage, const WPARAM wParam, const LPARAM lParam )
    {
        const auto windowCallbacks = reinterpret_cast<WindowCallbacks*>( ::GetWindowLongPtr( hWnd, GWLP_USERDATA ) );

        switch( uMessage )
        {
            case WM_CREATE:
            {
                TrackWindow( hWnd );
#if USE_CUSTOM_TOOLBAR_HEADER
                RECT rect;
                ::GetWindowRect( hWnd, &rect );

                ::SetWindowPos( hWnd, nullptr,
                    rect.left, rect.top,
                    rect.right - rect.left, rect.bottom - rect.top,
                    SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE );
#endif
            }
            break;

            case WM_CLOSE:
            {
                if( windowCallbacks != nullptr && windowCallbacks->onWindowClosed != nullptr )
                {
                    windowCallbacks->onWindowClosed( hWnd, windowCallbacks->userPtr );
                }

                ::DestroyWindow( hWnd );
            }
            break;

            case WM_DESTROY:
            {
                UntrackWindow( hWnd );
            }
            break;

#if USE_CUSTOM_TOOLBAR_HEADER
            case WM_NCCALCSIZE:
            {
                if( !wParam )
                {
                    return ::DefWindowProc( hWnd, uMessage, wParam, lParam );
                }

                zp_uint32_t dpi = ::GetDpiForWindow( hWnd );

                zp_int32_t frameX = ::GetSystemMetricsForDpi( SM_CXFRAME, dpi );
                zp_int32_t frameY = ::GetSystemMetricsForDpi( SM_CYFRAME, dpi );
                zp_int32_t padding = ::GetSystemMetricsForDpi( SM_CXPADDEDBORDER, dpi );

                auto lpNCCalcSizeParams = reinterpret_cast<NCCALCSIZE_PARAMS*>( lParam );
                lpNCCalcSizeParams->rgrc[ 0 ].right -= frameX + padding;
                lpNCCalcSizeParams->rgrc[ 0 ].left += frameX + padding;
                lpNCCalcSizeParams->rgrc[ 0 ].bottom -= frameY + padding;
            }
            break;
#endif
            case WM_GETMINMAXINFO:
            {
                if( windowCallbacks != nullptr )
                {
                    Size2Di minSize = windowCallbacks->minSize;
                    Size2Di maxSize = windowCallbacks->maxSize;
                    if( windowCallbacks->onWindowGetMinMaxSize != nullptr )
                    {
                        windowCallbacks->onWindowGetMinMaxSize( hWnd, minSize, maxSize, windowCallbacks->userPtr );
                    }

                    auto lpMMI = reinterpret_cast<LPMINMAXINFO>( lParam );
                    lpMMI->ptMinTrackSize = { .x = minSize.width, .y = minSize.height };
                    lpMMI->ptMaxSize = { .x = maxSize.width, .y = maxSize.height };
                    lpMMI->ptMaxTrackSize = { .x = maxSize.width, .y = maxSize.height };
                }
            }
            break;

            case WM_WINDOWPOSCHANGED:
            {
                if( windowCallbacks != nullptr && windowCallbacks->onWindowResize != nullptr )
                {
                    auto pos = reinterpret_cast<LPWINDOWPOS>( lParam );
                    if( ( ~pos->flags & SWP_NOSIZE ) == SWP_NOSIZE )
                    {
                        const DWORD style = ::GetWindowLong( hWnd, GWL_STYLE );
                        const DWORD exStyle = ::GetWindowLong( hWnd, GWL_EXSTYLE );

                        RECT rect;
                        ::SetRectEmpty( &rect );
                        ::AdjustWindowRectEx( &rect, style, FALSE, exStyle );

                        const Size2Di size {
                            .width = static_cast<zp_int32_t>( pos->cx - ( rect.right - rect.left ) ),
                            .height = static_cast<zp_int32_t>( pos->cy - ( rect.bottom - rect.top ) )
                        };
                        windowCallbacks->onWindowResize( hWnd, size, windowCallbacks->userPtr );
                    }
                }
            }
            break;

            case WM_KILLFOCUS:
            {
                if( windowCallbacks != nullptr && windowCallbacks->onWindowFocus != nullptr )
                {
                    windowCallbacks->onWindowFocus( hWnd, false, windowCallbacks->userPtr );
                }
            }
            break;

            case WM_SETFOCUS:
            {
                if( windowCallbacks != nullptr && windowCallbacks->onWindowFocus != nullptr )
                {
                    windowCallbacks->onWindowFocus( hWnd, true, windowCallbacks->userPtr );
                }
            }
            break;

            case WM_KEYDOWN:
            case WM_KEYUP:
            case WM_SYSKEYDOWN:
            case WM_SYSKEYUP:
            {
                if( windowCallbacks != nullptr && windowCallbacks->onWindowKeyEvent != nullptr )
                {
                    WORD vkCode = LOWORD( wParam ); // virtual-key code

                    const WORD keyFlags = HIWORD( lParam );

                    WORD scanCode = LOBYTE( keyFlags ); // scan code

                    if( ( keyFlags & KF_EXTENDED ) == KF_EXTENDED )
                    {
                        scanCode = MAKEWORD( scanCode, 0xE0 );
                    }

                    const zp_bool_t wasKeyDown = ( keyFlags & KF_REPEAT ) == KF_REPEAT; // previous key-state flag, 1 on autorepeat
                    const WORD repeatCount = LOWORD( lParam ); // repeat count, > 0 if several keydown messages was combined into one message

                    const zp_bool_t isKeyReleased = ( keyFlags & KF_UP ) == KF_UP; // transition-state flag, 1 on keyup
                    const zp_bool_t isAltKeyDown = ( keyFlags & KF_ALTDOWN ) == KF_ALTDOWN;
                    const zp_bool_t isCtrlKeyDown = ( GetKeyState( VK_CONTROL ) & 0x8000 ) == 0x8000;
                    const zp_bool_t isShiftKeyDown = ( GetKeyState( VK_SHIFT ) & 0x8000 ) == 0x8000;

                    // if we want to distinguish these keys:
                    switch( vkCode )
                    {
                        case VK_SHIFT: // converts to VK_LSHIFT or VK_RSHIFT
                        case VK_CONTROL: // converts to VK_LCONTROL or VK_RCONTROL
                        case VK_MENU: // converts to VK_LMENU or VK_RMENU
                            vkCode = LOWORD( MapVirtualKey( scanCode, MAPVK_VSC_TO_VK_EX ) );
                            break;
                        default:
                            break;
                    }

                    const WindowKeyEvent event {
                        .keyCode = vkCode,
                        .repeatCount = repeatCount,
                        .isCtrlDown = isCtrlKeyDown,
                        .isShiftDown = isShiftKeyDown,
                        .isAltDown = isAltKeyDown,
                        .wasKeyDown = wasKeyDown,
                        .isKeyReleased = isKeyReleased,
                    };
                    windowCallbacks->onWindowKeyEvent( hWnd, event, windowCallbacks->userPtr );
                }
            }
            break;

            case WM_MOUSEMOVE:
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP:
            case WM_RBUTTONDOWN:
            case WM_RBUTTONUP:
            case WM_MBUTTONDOWN:
            case WM_MBUTTONUP:
            case WM_MOUSEWHEEL:
            {
                if( windowCallbacks != nullptr && windowCallbacks->onWindowMouseEvent != nullptr )
                {
                    const POINTS p = MAKEPOINTS( lParam );
                    const SHORT zDelta = GET_WHEEL_DELTA_WPARAM( wParam );

                    const WORD fwKeys = GET_KEYSTATE_WPARAM( wParam );
                    const zp_bool_t isCtrlDown = ( MK_CONTROL & fwKeys ) == MK_CONTROL;
                    const zp_bool_t isShiftDown = ( MK_SHIFT & fwKeys ) == MK_SHIFT;

                    const WindowMouseEvent event {
                        .x = p.x,
                        .y = p.y,
                        .zDelta = zDelta,
                        .isCtrlDown = isCtrlDown,
                        .isShiftDown = isShiftDown,
                    };
                    windowCallbacks->onWindowMouseEvent( hWnd, event, windowCallbacks->userPtr );
                }
            }
            break;

            case WM_LBUTTONDBLCLK:
            case WM_RBUTTONDBLCLK:
            case WM_MBUTTONDBLCLK:
            {
                POINTS p = MAKEPOINTS( lParam );
            }
            break;

            case WM_HELP:
            {
                if( windowCallbacks != nullptr && windowCallbacks->onWindowHelpEvent != nullptr )
                {
                    windowCallbacks->onWindowHelpEvent( hWnd, windowCallbacks->userPtr );
                }
            }
            break;

            case ZP_WINDOW_CMD:
            {
                switch( lParam )
                {
                    case WM_RBUTTONDOWN:
                    case WM_CONTEXTMENU:
                    {
                        POINT point;
                        ::GetCursorPos( &point );
                        HMENU hMenu = ::CreatePopupMenu();
                        if( hMenu != nullptr )
                        {
                            ::InsertMenu( hMenu, -1, MF_BYPOSITION, ZP_WINDOW_CMD_EXIT, "Exit" );

                            // NOTE: must set to foreground or the menu won't disappear properly
                            ::SetForegroundWindow( hWnd );

                            ::TrackPopupMenu( hMenu, TPM_BOTTOMALIGN, point.x, point.y, 0, hWnd, nullptr );
                            ::DestroyMenu( hMenu );
                        }
                    }
                    break;

                    default:
                        return DefWindowProc( hWnd, uMessage, wParam, lParam );
                }
            }
            break;

            case WM_COMMAND:
            {
                switch( LOWORD( wParam ) )
                {
                    case WM_RBUTTONDOWN:
                    case WM_CONTEXTMENU:
                    {
                        POINT point;
                        ::GetCursorPos( &point );
                        HMENU hMenu = ::CreatePopupMenu();
                        if( hMenu != nullptr )
                        {
                            ::InsertMenu( hMenu, -1, MF_BYPOSITION, ZP_WINDOW_CMD_EXIT, "Exit" );

                            // NOTE: must set to foreground or the menu won't disappear properly
                            ::SetForegroundWindow( hWnd );

                            ::TrackPopupMenu( hMenu, TPM_BOTTOMALIGN, point.x, point.y, 0, hWnd, nullptr );
                            ::DestroyMenu( hMenu );
                        }
                    }
                    break;

                    default:
                        return DefWindowProc( hWnd, uMessage, wParam, lParam );
                }
            }
            break;

            default:
                return ::DefWindowProc( hWnd, uMessage, wParam, lParam );
        }

        return 0;
    }

    enum
    {
        ZP_SYSTRAY_CMD = WM_USER,
        ZP_SYSTRAY_CMD_EXIT,
    };

    LRESULT CALLBACK SystemTrayProc( const HWND hWnd, const UINT uMessage, const WPARAM wParam, const LPARAM lParam )
    {
        switch( uMessage )
        {
            case WM_CREATE:
            {
                TrackWindow( hWnd );
            }
            break;

            case WM_CLOSE:
            {
                ::DestroyWindow( hWnd );
            }
            break;

            case WM_DESTROY:
            {
                auto notifyIconData = reinterpret_cast<PNOTIFYICONDATA>( ::GetWindowLongPtr( hWnd, GWLP_USERDATA ) );
                ZP_ASSERT( notifyIconData );

                ::Shell_NotifyIcon( NIM_DELETE, notifyIconData );

                ::HeapFree( ::GetProcessHeap(), HEAP_NO_SERIALIZE, notifyIconData );

                UntrackWindow( hWnd );
            }
            break;

            case ZP_SYSTRAY_CMD:
            {
                switch( lParam )
                {
                    case WM_RBUTTONDOWN:
                    case WM_CONTEXTMENU:
                    {
                        POINT point;
                        ::GetCursorPos( &point );
                        HMENU hMenu = ::CreatePopupMenu();
                        if( hMenu != nullptr )
                        {
                            ::InsertMenu( hMenu, -1, MF_BYPOSITION, ZP_SYSTRAY_CMD_EXIT, "Exit" );

                            // NOTE: must set to foreground or the menu won't disappear properly
                            ::SetForegroundWindow( hWnd );

                            ::TrackPopupMenu( hMenu, TPM_BOTTOMALIGN, point.x, point.y, 0, hWnd, nullptr );
                            ::DestroyMenu( hMenu );
                        }
                    }
                    break;

                    default:
                        return DefWindowProc( hWnd, uMessage, wParam, lParam );
                }
            }
            break;

            case WM_COMMAND:
            {
                const WORD wmId = LOWORD( wParam );
                const WORD wmEvent = HIWORD( wParam );

                switch( wmId )
                {
                    case ZP_SYSTRAY_CMD_EXIT:
                    {
                        ::DestroyWindow( hWnd );
                    }
                    break;

                    default:
                        return DefWindowProc( hWnd, uMessage, wParam, lParam );
                }
            }
            break;

            default:
                return DefWindowProc( hWnd, uMessage, wParam, lParam );
        }

        return 0;
    }

    void PrintLastErrorMsg( const char* msg )
    {
        const DWORD errorMessageID = ::GetLastError();
        if( errorMessageID != 0 )
        {
            LPSTR messageBuffer = nullptr;

            ::FormatMessage(
                FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr,
                errorMessageID,
                MAKELANGID( LANG_NEUTRAL, SUBLANG_DEFAULT ),
                reinterpret_cast<LPSTR>( &messageBuffer ),
                0,
                nullptr );

            Log::error() << msg << ": [" << static_cast<zp_uint64_t>( errorMessageID ) << "] " << messageBuffer << Log::endl;

            ::LocalFree( messageBuffer );
        }
    }

    void PrintLastWSAErrorMsg( const char* msg )
    {
        const int errorMessageID = ::WSAGetLastError();
        if( errorMessageID != 0 )
        {
            LPSTR messageBuffer = nullptr;

            ::FormatMessage(
                FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                nullptr,
                errorMessageID,
                MAKELANGID( LANG_NEUTRAL, SUBLANG_DEFAULT ),
                reinterpret_cast<LPSTR>( &messageBuffer ),
                0,
                nullptr );

            Log::error() << msg << ": [" << errorMessageID << "] " << messageBuffer << Log::endl;

            ::LocalFree( messageBuffer );
        }
    }
} // namespace

namespace zp
{
    zp_char8_t Platform::PathSep = '\\';

    namespace
    {
        ATOM g_windowClassReg = 0;
    }

    WindowHandle Platform::OpenWindow( const OpenWindowDesc& desc )
    {
        HINSTANCE hInstance = desc.instanceHandle != nullptr ? static_cast<HINSTANCE>( desc.instanceHandle ) : ::GetModuleHandle( nullptr );

        if( g_windowClassReg == 0 )
        {
            const auto icon = ::LoadImage( hInstance, MAKEINTRESOURCE( 101 ), IMAGE_ICON, ::GetSystemMetrics( SM_CXSMICON ), ::GetSystemMetrics( SM_CYSMICON ), LR_DEFAULTCOLOR );
            const auto backgroundBrush = ::GetStockObject( DKGRAY_BRUSH );

            const WNDCLASSEX wndClass {
                .cbSize = sizeof( WNDCLASSEX ),
                .style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC,
                .lpfnWndProc = WindowProc,
                .cbClsExtra = 0,
                .cbWndExtra = 0,
                .hInstance = hInstance,
                .hIcon = ::LoadIcon( hInstance, MAKEINTRESOURCE( 101 ) ),
                .hCursor = ::LoadCursor( hInstance, IDC_ARROW ),
                .hbrBackground = static_cast<HBRUSH>( backgroundBrush ),
                .lpszMenuName = nullptr,
                .lpszClassName = kZeroPointClassName,
                .hIconSm = static_cast<HICON>( icon ),
            };

            g_windowClassReg = ::RegisterClassEx( &wndClass );
        }

        constexpr DWORD style = WS_SYSMENU | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_THICKFRAME;
        constexpr DWORD exStyle = WS_EX_APPWINDOW
#if ZP_DEBUG
                                  | WS_EX_ACCEPTFILES
#endif
            ;

        RECT rect {
            .left = desc.windowRect.offset.x,
            .top = desc.windowRect.offset.y,
            .right = desc.windowRect.size.width,
            .bottom = desc.windowRect.size.height
        };
        ::AdjustWindowRectEx( &rect, style, FALSE, exStyle );

        const LONG width = rect.right - rect.left;
        const LONG height = rect.bottom - rect.top;

        HWND hWnd = ::CreateWindowEx(
            exStyle,
            kZeroPointClassName,
            desc.title.c_str(),
            style,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            width,
            height,
            nullptr,
            nullptr,
            hInstance,
            nullptr );
        ZP_ASSERT( hWnd );

        ::SetWindowLongPtr( hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( desc.callbacks ) );

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
        constexpr DWORD DWMWA_USE_IMMERSIVE_DARK_MODE = 20;
#endif // DWMWA_USE_IMMERSIVE_DARK_MODE

        // set dark mode by default
        constexpr BOOL useDarkMode = true;
        if( FAILED( ::DwmSetWindowAttribute( hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDarkMode, sizeof( BOOL ) ) ) )
        {
            FAILED( ::DwmSetWindowAttribute( hWnd, 19, &useDarkMode, sizeof( BOOL ) ) );
        }

        ::ShowWindow( hWnd, desc.showWindow ? SW_SHOW : SW_HIDE );
        ::UpdateWindow( hWnd );

        return { .handle = hWnd };
    }

    zp_bool_t Platform::DispatchWindowMessages( const WindowHandle windowHandle, zp_int32_t& exitCode )
    {
        zp_bool_t isClosed = false;

        HWND hWnd = static_cast<HWND>( windowHandle.handle );

        MSG msg {};
        while( ::PeekMessage( &msg, hWnd, 0, 0, PM_REMOVE ) != FALSE )
        {
            ::TranslateMessage( &msg );
            ::DispatchMessage( &msg );

            if( !isClosed && msg.message == WM_CLOSE )
            {
                exitCode = static_cast<zp_int32_t>( msg.wParam );
                isClosed = true;
            }
        }

        return isClosed;
    }

    zp_bool_t Platform::DispatchMessages( zp_int32_t& exitCode )
    {
        zp_bool_t isRunning = true;

        MSG msg {};
        while( ::PeekMessage( &msg, nullptr, 0, 0, PM_REMOVE ) != FALSE )
        {
            ::TranslateMessage( &msg );
            ::DispatchMessage( &msg );

            if( isRunning && msg.message == WM_QUIT )
            {
                exitCode = static_cast<zp_int32_t>( msg.wParam );
                isRunning = false;
            }
        }

        return isRunning;
    }

    void Platform::ShowWindow( const WindowHandle windowHandle, zp_bool_t show )
    {
        HWND hWnd = static_cast<HWND>( windowHandle.handle );
        if( ::IsWindow( hWnd ) != FALSE )
        {
            ::ShowWindow( hWnd, show ? SW_SHOW : SW_HIDE );
            ::UpdateWindow( hWnd );
        }
    }

    void Platform::CloseWindow( const WindowHandle windowHandle )
    {
        HWND hWnd = static_cast<HWND>( windowHandle.handle );
        if( ::IsWindow( hWnd ) != FALSE )
        {
            ::CloseWindow( hWnd );
        }
    }

    void Platform::SetWindowTitle( const WindowHandle windowHandle, const String& title )
    {
        HWND hWnd = static_cast<HWND>( windowHandle.handle );
        if( ::IsWindow( hWnd ) != FALSE )
        {
            ::SetWindowText( hWnd, title.c_str() );
        }
    }

    void Platform::SetWindowSize( const WindowHandle windowHandle, const Size2Di& size, const WindowFullscreenType windowFullscreenType )
    {
        HWND hWnd = static_cast<HWND>( windowHandle.handle );
        if( ::IsWindow( hWnd ) != FALSE )
        {
            DWORD flags = 0;
            switch( windowFullscreenType )
            {
                case WindowFullscreenType::Window:
                case WindowFullscreenType::BorderlessWindow:
                    break;
                case WindowFullscreenType::Fullscreen:
                    flags = CDS_FULLSCREEN;
                    break;
                default:
                    break;
            }

            DEVMODE deviceMode {
                .dmSize = sizeof( DEVMODE ),
            };
            ::EnumDisplaySettingsEx( nullptr, ENUM_CURRENT_SETTINGS, &deviceMode, 0 );

            ::ChangeDisplaySettingsEx( nullptr, &deviceMode, nullptr, flags, nullptr );

            const LONG style = ::GetWindowLong( hWnd, GWL_STYLE );
            const LONG exStyle = ::GetWindowLong( hWnd, GWL_EXSTYLE );

            RECT rect {
                .left = 0,
                .top = 0,
                .right = size.width,
                .bottom = size.height
            };
            ::AdjustWindowRectEx( &rect, style, FALSE, exStyle );

            ::SetWindowPos( hWnd, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top, SWP_NOMOVE | SWP_NOZORDER );
        }
    }

    namespace
    {
        ATOM g_systemTrayClassReg = 0;
    }

    SystemTrayHandle Platform::OpenSystemTray( const OpenSystemTrayDesc& desc )
    {
        HINSTANCE hInstance {};

        if( g_systemTrayClassReg == 0 )
        {
            const auto icon = ::LoadImage( hInstance, MAKEINTRESOURCE( 101 ), IMAGE_ICON, ::GetSystemMetrics( SM_CXSMICON ), ::GetSystemMetrics( SM_CYSMICON ), LR_DEFAULTCOLOR );
            const WNDCLASSEX wndClass {
                .cbSize = sizeof( WNDCLASSEX ),
                .style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC,
                .lpfnWndProc = SystemTrayProc,
                .cbClsExtra = 0,
                .cbWndExtra = 0,
                .hInstance = hInstance,
                .hIcon = ::LoadIcon( hInstance, MAKEINTRESOURCE( 101 ) ),
                .hCursor = ::LoadCursor( hInstance, IDC_ARROW ),
                .hbrBackground = static_cast<HBRUSH>( ::GetStockObject( DKGRAY_BRUSH ) ),
                .lpszMenuName = nullptr,
                .lpszClassName = kZeroPointSystemTrayClassName,
                .hIconSm = static_cast<HICON>( icon ),
            };

            g_systemTrayClassReg = ::RegisterClassEx( &wndClass );
        }

        void* mem = ::HeapAlloc( ::GetProcessHeap(), HEAP_NO_SERIALIZE, sizeof( NOTIFYICONDATA ) );
        auto notifyIconData = static_cast<PNOTIFYICONDATA>( mem );

        HWND hWnd = ::CreateWindowEx(
            0,
            kZeroPointSystemTrayClassName,
            "SystemTray",
            0,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            CW_USEDEFAULT,
            nullptr,
            nullptr,
            hInstance,
            nullptr );
        ZP_ASSERT( hWnd );

        const zp_int32_t cx = ::GetSystemMetrics( SM_CXSMICON );
        const zp_int32_t cy = ::GetSystemMetrics( SM_CYSMICON );

        const auto icon = ::LoadImage( hInstance, MAKEINTRESOURCE( 101 ), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR );
        *notifyIconData = {
            .cbSize = sizeof( NOTIFYICONDATA ),
            .hWnd = hWnd,
            .uID = *reinterpret_cast<UINT*>( notifyIconData ),
            .uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP,
            .uCallbackMessage = ZP_SYSTRAY_CMD,
            .hIcon = static_cast<HICON>( icon ),
            .uVersion = NOTIFYICON_VERSION_4,
        };
        zp_strncpy( notifyIconData->szTip, desc.tip.c_str(), desc.tip.length() );
        zp_strncpy( notifyIconData->szInfo, desc.info.c_str(), desc.info.length() );

        const WINBOOL ok = ::Shell_NotifyIcon( NIM_ADD, notifyIconData );
        if( ok != FALSE )
        {
            ::SetWindowLongPtr( hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( notifyIconData ) );
        }
        else
        {
            ::HeapFree( ::GetProcessHeap(), HEAP_NO_SERIALIZE, notifyIconData );

            ::DestroyWindow( hWnd );

            hWnd = nullptr;
            notifyIconData = nullptr;
        }

        return { .handle = notifyIconData };
    }

    void Platform::CloseSystemTray( const SystemTrayHandle systemTrayHandle )
    {
        if( systemTrayHandle.handle )
        {
            // PNOTIFYICONDATA notifyIconData = reinterpret_cast<PNOTIFYICONDATA>( systemTrayHandle.m_handle );
            //
            //::Shell_NotifyIcon( NIM_DELETE, notifyIconData );
            //
            //::HeapFree( ::GetProcessHeap(), HEAP_NO_SERIALIZE, notifyIconData );
        }
    }

    ConsoleHandle Platform::OpenConsole()
    {
        const WINBOOL ok = ::AllocConsole();
        return { .handle = ok != FALSE ? zp_handle_t( ~0 ) : nullptr };
    }

    zp_bool_t Platform::CloseConsole( const ConsoleHandle )
    {
        const WINBOOL ok = ::FreeConsole();
        return ok != FALSE;
    }

    zp_bool_t Platform::SetConsoleTitle( const ConsoleHandle, const String& title )
    {
        const WINBOOL ok = ::SetConsoleTitle( title.c_str() );
        return ok != FALSE;
    }

    void* Platform::AllocateSystemMemory( void* baseAddress, const zp_size_t size )
    {
        const zp_size_t allocationInPageSize = GetMemoryPageSize( size );

        void* ptr = ::VirtualAlloc( baseAddress, allocationInPageSize, MEM_RESERVE, PAGE_NOACCESS );
        return ptr;
    }

    void Platform::FreeSystemMemory( void* ptr )
    {
        ::VirtualFree( ptr, 0, MEM_RELEASE );
    }

    zp_size_t Platform::GetMemoryPageSize( const zp_size_t size )
    {
        SYSTEM_INFO systemInfo;
        ::GetSystemInfo( &systemInfo );

        const zp_size_t systemPageSize = systemInfo.dwPageSize;

        const zp_size_t requestedSize = size > systemPageSize ? size : systemPageSize;
        const zp_size_t allocationInPageSize = ( requestedSize & ( systemPageSize - 1 ) ) + requestedSize;
        return allocationInPageSize;
    }

    void* Platform::CommitMemoryPage( void** ptr, const zp_size_t size )
    {
        void* page = ::VirtualAlloc( *ptr, size, MEM_COMMIT, PAGE_READWRITE );

        const zp_size_t allocationInPageSize = GetMemoryPageSize( size );
        *ptr = static_cast<zp_uint8_t*>( *ptr ) + allocationInPageSize;
        return page;
    }

    void Platform::DecommitMemoryPage( void* ptr, const zp_size_t size )
    {
        ::VirtualFree( ptr, size, MEM_DECOMMIT );
    }

    zp_size_t Platform::GetCurrentDir( char* path, zp_size_t maxPathLength )
    {
        const zp_size_t length = ::GetCurrentDirectory( 0, nullptr );
        ZP_ASSERT( length < maxPathLength );

        ::GetCurrentDirectory( maxPathLength, path );
        return length;
    }

    String Platform::GetCurrentDirStr( char* path, zp_size_t maxPathLength )
    {
        return String::As( path, GetCurrentDir( path, maxPathLength ) );
    }

    zp_bool_t Platform::CreateDirectory( const char* path )
    {
        BOOL directoryCreated = ::CreateDirectory( path, nullptr );

        if( directoryCreated == FALSE )
        {
            const DWORD error = ::GetLastError();
            if( error == ERROR_ALREADY_EXISTS )
            {
                directoryCreated = TRUE;
            }
        }

        return directoryCreated != FALSE;
    }

    zp_bool_t Platform::DirectoryExists( const char* path )
    {
        const DWORD attr = ::GetFileAttributes( path );
        const zp_bool_t exists = ( attr != INVALID_FILE_ATTRIBUTES ) && ( ( attr & FILE_ATTRIBUTE_DIRECTORY ) == FILE_ATTRIBUTE_DIRECTORY );
        return exists;
    }

    zp_bool_t Platform::FileExists( const char* filePath )
    {
        const DWORD attr = ::GetFileAttributes( filePath );
        const zp_bool_t exists = ( attr != INVALID_FILE_ATTRIBUTES ) && ( ( attr & FILE_ATTRIBUTE_DIRECTORY ) != FILE_ATTRIBUTE_DIRECTORY );
        return exists;
    }

    zp_bool_t Platform::FileCopy( const char* srcFilePath, const char* dstFilePath, zp_bool_t force )
    {
        const BOOL ok = ::CopyFile( srcFilePath, dstFilePath, force ? FALSE : TRUE );
        return ok != FALSE;
    }

    zp_bool_t Platform::FileMove( const char* srcFilePath, const char* dstFilePath )
    {
        const BOOL ok = ::MoveFile( srcFilePath, dstFilePath );
        return ok != FALSE;
    }

    FileHandle Platform::OpenFileHandle( const char* filePath, OpenFileMode openFileMode, CreateFileMode createFileMode, FileCachingMode fileCachingMode )
    {
        DWORD access = 0;
        DWORD shareMode = 0;
        DWORD createDesc = 0;
        DWORD attributes = 0;

        constexpr FixedArray createModeMap {
            OPEN_EXISTING,
            OPEN_ALWAYS,
            CREATE_ALWAYS,
            CREATE_NEW,
            TRUNCATE_EXISTING
        };
        ZP_STATIC_ASSERT( createModeMap.length() == CreateFileMode_Count );

        createDesc = createModeMap[ createFileMode ];

        switch( openFileMode )
        {
            case ZP_OPEN_FILE_MODE_READ:
                access = FILE_GENERIC_READ;
                shareMode = FILE_SHARE_READ;
                attributes = FILE_ATTRIBUTE_READONLY;
                break;

            case ZP_OPEN_FILE_MODE_WRITE:
                access = FILE_GENERIC_WRITE;
                shareMode = FILE_SHARE_WRITE;
                attributes = FILE_ATTRIBUTE_NORMAL;
                break;

            case ZP_OPEN_FILE_MODE_READ_WRITE:
                access = FILE_ALL_ACCESS;
                shareMode = FILE_SHARE_READ | FILE_SHARE_WRITE;
                attributes = FILE_ATTRIBUTE_NORMAL;
                break;

            default:
                ZP_INVALID_CODE_PATH();
                break;
        }

        TestFlag( attributes, fileCachingMode, ZP_FILE_CACHING_MODE_SEQUENTIAL, FILE_FLAG_SEQUENTIAL_SCAN );
        TestFlag( attributes, fileCachingMode, ZP_FILE_CACHING_MODE_RANDOM_ACCESS, FILE_FLAG_RANDOM_ACCESS );
        TestFlag( attributes, fileCachingMode, ZP_FILE_CACHING_MODE_NO_BUFFERING, FILE_FLAG_NO_BUFFERING );
        TestFlag( attributes, fileCachingMode, ZP_FILE_CACHING_MODE_WRITE_THROUGH, FILE_FLAG_WRITE_THROUGH );

        zp_handle_t fileHandle = ::CreateFile(
            filePath,
            access,
            shareMode,
            nullptr,
            createDesc,
            attributes,
            nullptr );
        if( fileHandle == nullptr )
        {
            PrintLastErrorMsg( "" );
        }

        return { .handle = fileHandle };
    }

    FileHandle Platform::OpenTempFileHandle( const char* tempFileNamePrefix, const char* tempFileNameExtension, FileCachingMode fileCachingMode )
    {
        FilePath tempPath;
        const zp_size_t len = ::GetTempPath( FilePath::kMaxFilePath, tempPath.str() );

        tempPath /= "ZeroPoint";

        ::CreateDirectory( tempPath.c_str(), nullptr );

        const zp_time_t unique = Platform::TimeNow();

        MutableFixedString64 uniqueStr;
        uniqueStr.appendFormat( "%x", unique );

        const char* fileNamePrefix = tempFileNamePrefix != nullptr ? tempFileNamePrefix : "tmp";
        const char* extension = tempFileNameExtension != nullptr ? tempFileNameExtension : "tmp";

        tempPath = tempPath / fileNamePrefix + "-" + uniqueStr + "." + extension;

        DWORD attributes = FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE;

        TestFlag( attributes, fileCachingMode, ZP_FILE_CACHING_MODE_SEQUENTIAL, FILE_FLAG_SEQUENTIAL_SCAN );
        TestFlag( attributes, fileCachingMode, ZP_FILE_CACHING_MODE_RANDOM_ACCESS, FILE_FLAG_RANDOM_ACCESS );
        TestFlag( attributes, fileCachingMode, ZP_FILE_CACHING_MODE_NO_BUFFERING, FILE_FLAG_NO_BUFFERING );
        TestFlag( attributes, fileCachingMode, ZP_FILE_CACHING_MODE_WRITE_THROUGH, FILE_FLAG_WRITE_THROUGH );

        zp_handle_t fileHandle = ::CreateFile(
            tempPath.c_str(),
            FILE_ALL_ACCESS,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            CREATE_ALWAYS,
            attributes,
            nullptr );
        return { .handle = fileHandle };
    }

    void Platform::SeekFile( FileHandle fileHandle, const zp_ptrdiff_t distanceToMoveInBytes, const MoveMethod moveMethod )
    {
        const LARGE_INTEGER distance {
            .QuadPart = distanceToMoveInBytes,
        };

        constexpr FixedArray moveMethodMapping {
            FILE_BEGIN,
            FILE_CURRENT,
            FILE_END
        };

        ::SetFilePointerEx( fileHandle.handle, distance, nullptr, moveMethodMapping[ moveMethod ] );
    }

    zp_size_t Platform::GetFileSize( FileHandle fileHandle )
    {
        LARGE_INTEGER fileSize;
        const BOOL ok = ::GetFileSizeEx( fileHandle.handle, &fileSize );
        return ok != FALSE ? static_cast<zp_size_t>( fileSize.QuadPart ) : 0;
    }

    void Platform::CloseFileHandle( const FileHandle fileHandle )
    {
        ::CloseHandle( fileHandle.handle );
    }

    zp_size_t Platform::ReadFile( const FileHandle fileHandle, void* buffer, const zp_size_t bytesToRead )
    {
        DWORD bytesRead = 0;
        const BOOL ok = ::ReadFile( fileHandle.handle, buffer, bytesToRead, &bytesRead, nullptr );
        return ok != FALSE ? bytesRead : 0;
    }

    zp_size_t Platform::WriteFile( const FileHandle fileHandle, const void* data, const zp_size_t size )
    {
        DWORD bytesWritten = 0;
        const BOOL ok = ::WriteFile( fileHandle.handle, data, size, &bytesWritten, nullptr );

        return ok != FALSE ? bytesWritten : 0;
    }

    MemoryMappedFileHandle Platform::OpenMemoryMappedFileHandle( const FileHandle fileHandle, OpenMemoryMappedFileMode openMemoryMappedFileMode, zp_size_t length )
    {
        constexpr FixedArray openFileMap {
            PAGE_READONLY,
            PAGE_WRITECOPY,
            PAGE_READWRITE,
            PAGE_EXECUTE_READ,
            PAGE_EXECUTE_WRITECOPY,
            PAGE_EXECUTE_READWRITE,
        };
        ZP_STATIC_ASSERT( openFileMap.length() == OpenMemoryMappedFileMode_Count );

        const DWORD flags = openFileMap[ openMemoryMappedFileMode ];
        const DWORD hiMaxSize = DWORD( length >> 32 );
        const DWORD loMaxSize = DWORD( length );
        const HANDLE handle = ::CreateFileMapping( fileHandle.handle, nullptr, flags, hiMaxSize, loMaxSize, nullptr );

        if( handle == nullptr )
        {
            PrintLastErrorMsg( "Filed to create Memory Mapped File" );
        }

        return { .handle = handle };
    }

    void Platform::CloseMemoryMappedFileHandle( const MemoryMappedFileHandle memoryMappedFileHandle )
    {
        ::CloseHandle( memoryMappedFileHandle.handle );
    }

    MemoryMappedFileView Platform::MapViewOfMemoryMappedFile( const MemoryMappedFileHandle memoryMappedFileHandle, MapViewOfMemoryMappedFileMode viewMode, const zp_size_t offset, const zp_size_t length )
    {
        constexpr FixedArray mapViewMap {
            FILE_MAP_READ,
            FILE_MAP_WRITE,
            FILE_MAP_ALL_ACCESS,
        };
        ZP_STATIC_ASSERT( mapViewMap.length() == MapViewOfMemoryMappedFileMode_Count );

        SYSTEM_INFO systemInfo {};
        ::GetSystemInfo( &systemInfo );

        const zp_size_t alignedOffset = ( offset / systemInfo.dwAllocationGranularity ) * systemInfo.dwAllocationGranularity;
        const zp_size_t alignedLength = ( offset % systemInfo.dwAllocationGranularity ) + length;

        const DWORD flags = mapViewMap[ viewMode ];
        const DWORD hiOffset = DWORD( alignedOffset >> 32 );
        const DWORD loOffset = DWORD( alignedOffset );

        LPVOID view = ::MapViewOfFile( memoryMappedFileHandle.handle, flags, hiOffset, loOffset, alignedLength );
        if( view == nullptr )
        {
            PrintLastErrorMsg( "Failed to Map View of Memory Mapped File" );
        }

        const zp_ptrdiff_t viewOffset = offset - alignedOffset;

        return {
            .mappedView { view, alignedLength },
            .view { ZP_OFFSET_PTR( view, viewOffset ), length }
        };
    }

    void Platform::UnmapViewOfMemoryMappedFile( MemoryMappedFileView view )
    {
        const BOOL ok = ::UnmapViewOfFile( view.mappedView.ptr() );
        if( !ok )
        {
            PrintLastErrorMsg( "Failed to Unmap View of Memory Mapped File" );
        }
    }

    zp_handle_t Platform::LoadExternalLibrary( const char* libraryPath )
    {
        HMODULE library = ::LoadLibrary( libraryPath );
        return library;
    }

    void Platform::UnloadExternalLibrary( zp_handle_t libraryHandle )
    {
        if( libraryHandle != nullptr )
        {
            ::FreeLibrary( static_cast<HMODULE>( libraryHandle ) );
        }
    }

    ProcAddressFunc Platform::GetProcAddress( zp_handle_t libraryHandle, const char* name )
    {
        FARPROC procAddress = ::GetProcAddress( static_cast<HMODULE>( libraryHandle ), name );
        return static_cast<ProcAddressFunc>( procAddress );
    }

    void Platform::Exit( zp_int32_t exitCode )
    {
        ::exit( exitCode );
    }

    zp_handle_t Platform::AllocateThreadPool( zp_uint32_t minThreads, zp_uint32_t maxThreads )
    {
        void* mem = ::HeapAlloc( ::GetProcessHeap(), HEAP_NO_SERIALIZE, sizeof( TP_CALLBACK_ENVIRON ) );

        PTP_CALLBACK_ENVIRON callbackEnviron = static_cast<PTP_CALLBACK_ENVIRON>( mem );
        ::InitializeThreadpoolEnvironment( callbackEnviron );

        PTP_POOL pool = ::CreateThreadpool( nullptr );
        PTP_CLEANUP_GROUP cleanupGroup = ::CreateThreadpoolCleanupGroup();

        ::SetThreadpoolCallbackPool( callbackEnviron, pool );
        ::SetThreadpoolCallbackCleanupGroup( callbackEnviron, cleanupGroup, nullptr );

        ::SetThreadpoolThreadMinimum( pool, minThreads );
        ::SetThreadpoolThreadMaximum( pool, maxThreads );

        return callbackEnviron;
    }

    void Platform::FreeThreadPool( zp_handle_t threadPool )
    {
        PTP_CALLBACK_ENVIRON callbackEnviron = static_cast<PTP_CALLBACK_ENVIRON>( threadPool );
        ::CloseThreadpoolCleanupGroupMembers( callbackEnviron->CleanupGroup, FALSE, nullptr );
        ::CloseThreadpoolCleanupGroup( callbackEnviron->CleanupGroup );
        ::CloseThreadpool( callbackEnviron->Pool );

        ::HeapFree( ::GetProcessHeap(), HEAP_NO_SERIALIZE, threadPool );
    }

    ThreadHandle Platform::CreateThread( ThreadFunc threadFunc, void* param, const zp_size_t stackSize, zp_uint32_t* outThreadId )
    {
        DWORD threadId;
        HANDLE threadHandle = ::CreateThread(
            nullptr,
            stackSize,
            reinterpret_cast<LPTHREAD_START_ROUTINE>( threadFunc ),
            param,
            THREAD_SET_INFORMATION,
            &threadId );
        ZP_ASSERT( threadHandle );

        if( outThreadId != nullptr )
        {
            *outThreadId = threadId;
        }

        return { .handle = threadHandle };
    }

    ThreadHandle Platform::GetCurrentThread()
    {
        HANDLE threadHandle = ::GetCurrentThread();
        return { .handle = threadHandle };
    }

    zp_uint32_t Platform::GetCurrentThreadId()
    {
        const DWORD threadId = ::GetCurrentThreadId();
        return static_cast<zp_uint32_t>( threadId );
    }

    void Platform::YieldCurrentThread()
    {
        ::YieldProcessor();
    }

    void Platform::SleepCurrentThread( zp_uint64_t milliseconds )
    {
        ::Sleep( milliseconds );
    }

    zp_uint32_t Platform::GetThreadId( ThreadHandle threadHandle )
    {
        const DWORD threadId = ::GetThreadId( static_cast<HANDLE>( threadHandle.handle ) );
        return static_cast<zp_uint32_t>( threadId );
    }

    void Platform::SetThreadName( ThreadHandle threadHandle, const String& threadName )
    {
        //::SetThreadDescription();

        // Code from: https://docs.microsoft.com/en-us/archive/blogs/stevejs/naming-threads-in-win32-and-net
#pragma pack( push, 8 )
        typedef struct tagTHREADNAME_INFO
        {
            DWORD dwType; // Must be 0x1000.
            LPCSTR szName; // Pointer to name (in user addr space).
            DWORD dwThreadID; // Thread ID (-1=caller thread).
            DWORD dwFlags; // Reserved for future use, must be zero.
        } THREADNAME_INFO;
#pragma pack( pop )

        THREADNAME_INFO info {
            .dwType = 0x1000,
            .szName = threadName.c_str(),
            .dwThreadID = ::GetThreadId( static_cast<HANDLE>( threadHandle.handle ) ),
            .dwFlags = 0,
        };

#pragma warning( push )
#pragma warning( disable : 6320 6322 )
        try
        {
            constexpr DWORD MS_VC_EXCEPTION = 0x406D1388;
            RaiseException( MS_VC_EXCEPTION, 0, sizeof( THREADNAME_INFO ) / sizeof( const ULONG_PTR* ), reinterpret_cast<const ULONG_PTR*>( &info ) );
        }
        catch( ... )
        {
        }
#pragma warning( pop )
    }

    void Platform::SetThreadPriority( const ThreadHandle threadHandle, zp_int32_t priority )
    {
        ::SetThreadPriority( threadHandle.handle, priority );
    }

    zp_int32_t Platform::GetThreadPriority( const ThreadHandle threadHandle )
    {
        const zp_int32_t priority = ::GetThreadPriority( threadHandle.handle );
        return priority;
    }

    void Platform::SetThreadAffinity( const ThreadHandle threadHandle, zp_uint64_t affinityMask )
    {
        ::SetThreadAffinityMask( threadHandle.handle, affinityMask );
    }

    void Platform::SetThreadIdealProcessor( const ThreadHandle threadHandle, zp_uint32_t processorIndex )
    {
        SYSTEM_INFO systemInfo;
        ::GetSystemInfo( &systemInfo );

        processorIndex = zp_clamp<zp_uint32_t>( processorIndex, 0, systemInfo.dwNumberOfProcessors );

        const zp_uint64_t requestedMask = 1 << processorIndex;
        if( ( systemInfo.dwActiveProcessorMask & requestedMask ) == requestedMask )
        {
            PROCESSOR_NUMBER processorNumber {
                .Number = static_cast<BYTE>( processorIndex & zp_limit<zp_uint8_t>::max() )
            };

            ::SetThreadIdealProcessorEx( threadHandle.handle, &processorNumber, nullptr );
        }
    }

    void Platform::CloseThread( const ThreadHandle threadHandle )
    {
        ::CloseHandle( threadHandle.handle );
    }

    void Platform::JoinThreads( const ThreadHandle* threadHandles, const zp_size_t threadHandleCount )
    {
        HANDLE handles[ threadHandleCount ];
        for( zp_size_t i = 0; i < threadHandleCount; ++i )
        {
            handles[ i ] = threadHandles[ i ].handle;
        }

        ::WaitForMultipleObjects( threadHandleCount, handles, TRUE, INFINITE );
    }

    zp_uint32_t Platform::GetProcessorCount()
    {
        SYSTEM_INFO systemInfo;
        ::GetSystemInfo( &systemInfo );
        return systemInfo.dwNumberOfProcessors;
    }

    zp_time_t Platform::TimeNow()
    {
        LARGE_INTEGER val;
        ::QueryPerformanceCounter( &val );
        return val.QuadPart;
    }

    zp_time_t Platform::TimeFrequency()
    {
        LARGE_INTEGER val;
        ::QueryPerformanceFrequency( &val );
        return val.QuadPart;
    }

    zp_uint64_t Platform::TimeCycles()
    {
        const zp_uint64_t cycles = ::__rdtsc();
        return cycles;
    }

    namespace
    {
        thread_local tm t_tm;
        const zp_uint16_t kBaseYear = 1900;
    } // namespace

    DateTime Platform::DateTimeNowLocal()
    {
        timeval currentTimeOfDay {};
        ::gettimeofday( &currentTimeOfDay, nullptr );

        const time_t seconds = currentTimeOfDay.tv_sec;
        const auto err = ::localtime_s( &t_tm, &seconds );
        ZP_ASSERT_MSG( err == 0, "" );

        return {
            .year = t_tm.tm_year + kBaseYear,
            .month = t_tm.tm_mon,
            .day = t_tm.tm_mday,
            .hour = t_tm.tm_hour,
            .minute = t_tm.tm_min,
            .second = t_tm.tm_sec,
            .microseconds = static_cast<zp_int32_t>( currentTimeOfDay.tv_usec ),
            .year_day = t_tm.tm_yday,
            .week_day = t_tm.tm_wday,
            .is_dst = t_tm.tm_isdst
        };
    }

    DateTime Platform::DateTimeNowUTC()
    {
        timeval currentTimeOfDay {};
        ::gettimeofday( &currentTimeOfDay, nullptr );

        const time_t seconds = currentTimeOfDay.tv_sec;
        const auto err = ::gmtime_s( &t_tm, &seconds );
        ZP_ASSERT_MSG( err == 0, "" );

        return {
            .year = t_tm.tm_year + kBaseYear,
            .month = t_tm.tm_mon,
            .day = t_tm.tm_mday,
            .hour = t_tm.tm_hour,
            .minute = t_tm.tm_min,
            .second = t_tm.tm_sec,
            .microseconds = static_cast<zp_int32_t>( currentTimeOfDay.tv_usec ),
            .year_day = t_tm.tm_yday,
            .week_day = t_tm.tm_wday,
            .is_dst = t_tm.tm_isdst
        };
    }

    zp_size_t Platform::DateTimeToString( const DateTime& dateTime, char* str, const zp_size_t length, const char* format )
    {
        const tm time {
            .tm_sec = dateTime.second,
            .tm_min = dateTime.minute,
            .tm_hour = dateTime.hour,
            .tm_mday = dateTime.day,
            .tm_mon = dateTime.month,
            .tm_year = dateTime.year - 1900,
            .tm_wday = dateTime.week_day,
            .tm_yday = dateTime.year_day,
            .tm_isdst = dateTime.is_dst,
        };

        zp_size_t end;

        // m_handle special case of %S. to append milliseconds to the seconds
        if( const char* milli = zp_strstr( format, "%S." ) )
        {
            milli += zp_strlen( "%S." );

            MutableFixedString64 formatBuffer;
            formatBuffer.append( format, milli - format );
            formatBuffer.appendFormat( "%03d", dateTime.microseconds / 1000 );
            formatBuffer.append( milli );

            end = ::strftime( str, length, formatBuffer.c_str(), &time );
        }
        else
        {
            end = ::strftime( str, length, format, &time );
        }

        return end;
    }

    zp_float64_t Platform::TimeDurationMS( const zp_time_t startTime )
    {
        const zp_float64_t durationMS = static_cast<zp_float64_t>( 1000 * ( TimeNow() - startTime ) ) / static_cast<zp_float64_t>( TimeFrequency() );
        return durationMS;
    }

    MessageBoxResult Platform::ShowMessageBox( zp_handle_t windowHandle, const char* title, const char* message, const MessageBoxType messageBoxType, const MessageBoxButton messageBoxButton )
    {
        constexpr FixedArray buttonMap {
            MB_OK,
            MB_OKCANCEL,
            MB_RETRYCANCEL,
            MB_HELP,
            MB_YESNO,
            MB_YESNOCANCEL,
            MB_ABORTRETRYIGNORE,
            MB_CANCELTRYCONTINUE,
        };
        constexpr FixedArray typeMap {
            MB_ICONINFORMATION,
            MB_ICONWARNING,
            MB_ICONERROR,
        };

        HWND hWnd = static_cast<HWND>( windowHandle );
        const UINT type = typeMap[ messageBoxType ] | buttonMap[ messageBoxButton ];

        const int msgResult = ::MessageBoxEx( hWnd, message, title, type, 0 );

        constexpr FixedArray resultMap {
            ZP_MESSAGE_BOX_RESULT_ABORT, // not used
            ZP_MESSAGE_BOX_RESULT_OK,
            ZP_MESSAGE_BOX_RESULT_CANCEL,
            ZP_MESSAGE_BOX_RESULT_ABORT,
            ZP_MESSAGE_BOX_RESULT_RETRY,
            ZP_MESSAGE_BOX_RESULT_IGNORE,
            ZP_MESSAGE_BOX_RESULT_YES,
            ZP_MESSAGE_BOX_RESULT_NO,
            ZP_MESSAGE_BOX_RESULT_CLOSE,
            ZP_MESSAGE_BOX_RESULT_HELP,
            ZP_MESSAGE_BOX_RESULT_TRY_AGAIN,
            ZP_MESSAGE_BOX_RESULT_CONTINUE,
        };

        const MessageBoxResult result = resultMap[ msgResult ];
        return result;
    }

    void Platform::DebugBreak()
    {
#if ZP_DEBUG
        ::DebugBreak();
#endif
    }

    zp_int32_t Platform::ExecuteProcess( const char* process, const char* arguments )
    {
        STARTUPINFO startupinfo {
            .cb = sizeof( STARTUPINFO ),
        };

        DWORD returnCode = -1;

        MutableFixedString128 commandLine;
        commandLine.append( process );
        commandLine.append( ' ' );
        commandLine.append( arguments );

        PROCESS_INFORMATION processInformation {};
        const WINBOOL processCreated = ::CreateProcess(
            nullptr,
            commandLine.mutable_str(),
            nullptr,
            nullptr,
            FALSE,
            0,
            nullptr,
            nullptr,
            &startupinfo,
            &processInformation );

        if( processCreated != FALSE )
        {
            ::WaitForSingleObject( processInformation.hProcess, INFINITE );

            ::GetExitCodeProcess( processInformation.hProcess, &returnCode );

            ::CloseHandle( processInformation.hProcess );
            ::CloseHandle( processInformation.hThread );
        }
        else
        {
            PrintLastErrorMsg( "Failed to create process" );
        }

        return static_cast<zp_int32_t>( returnCode );
    }

    Semaphore Platform::CreateSemaphore( const zp_int32_t initialCount, const zp_int32_t maxCount, const char* name )
    {
        ZP_ASSERT( initialCount <= maxCount );

        HANDLE hSemaphore = ::CreateSemaphore( nullptr, initialCount, maxCount, name );
        if( hSemaphore == nullptr )
        {
            PrintLastErrorMsg( "Failed to create Semaphore" );
        }

        return { .handle = hSemaphore };
    }

    Platform::AcquireSemaphoreResult Platform::AcquireSemaphore( const Semaphore semaphore, const zp_time_t millisecondTimeout )
    {
        HANDLE hSemaphore = static_cast<HANDLE>( semaphore.handle );

        const DWORD result = ::WaitForSingleObject( hSemaphore, millisecondTimeout );
        switch( result )
        {
            case WAIT_OBJECT_0:
                return AcquireSemaphoreResult::Signaled;

            case WAIT_TIMEOUT:
                return AcquireSemaphoreResult::NotSignaled;

            case WAIT_ABANDONED:
                return AcquireSemaphoreResult::Abandoned;

            case WAIT_FAILED:
                PrintLastErrorMsg( "Failed to acquire Semaphore" );
                return AcquireSemaphoreResult::Failed;

            default:
                ZP_INVALID_CODE_PATH();
                return AcquireSemaphoreResult::Failed;
        }
    }

    zp_int32_t Platform::ReleaseSemaphore( const Semaphore semaphore, const zp_int32_t releaseCount )
    {
        HANDLE hSemaphore = static_cast<HANDLE>( semaphore.handle );

        LONG prevReleaseCount;
        const WINBOOL ok = ::ReleaseSemaphore( hSemaphore, releaseCount, &prevReleaseCount );
        if( ok == FALSE )
        {
            PrintLastErrorMsg( "Failed to release Semaphore" );
        }

        return prevReleaseCount;
    }

    zp_bool_t Platform::CloseSemaphore( const Semaphore semaphore )
    {
        HANDLE hSemaphore = static_cast<HANDLE>( semaphore.handle );

        const WINBOOL ok = ::CloseHandle( hSemaphore );
        if( ok == FALSE )
        {
            PrintLastErrorMsg( "" );
        }

        return ok;
    }

    Mutex Platform::CreateMutex( const zp_bool_t initialOwner, const char* name )
    {
        HANDLE hMutex = ::CreateMutex( nullptr, initialOwner, name );
        if( hMutex == nullptr )
        {
            PrintLastErrorMsg( "Failed to create Mutex" );
        }

        return { .handle = hMutex };
    }

    AcquireMutexResult Platform::AcquireMutex( const Mutex mutex, const zp_time_t millisecondTimeout )
    {
        HANDLE hSemaphore = mutex.handle;

        const DWORD result = ::WaitForSingleObject( hSemaphore, millisecondTimeout );
        switch( result )
        {
            case WAIT_OBJECT_0:
                return AcquireMutexResult::Acquired;

            case WAIT_ABANDONED:
                return AcquireMutexResult::Abandoned;

            case WAIT_FAILED:
                PrintLastErrorMsg( "Failed to acquire Mutex" );
                return AcquireMutexResult::Failed;

            default:
                ZP_INVALID_CODE_PATH();
                return AcquireMutexResult::Failed;
        }
    }

    zp_bool_t Platform::ReleaseMutex( const Mutex mutex )
    {
        HANDLE hMutex = mutex.handle;

        const WINBOOL ok = ::ReleaseMutex( hMutex );
        if( ok == FALSE )
        {
            PrintLastErrorMsg( "Failed to release Mutex" );
        }

        return ok != FALSE;
    }

    zp_bool_t Platform::CloseMutex( const Mutex mutex )
    {
        HANDLE hMutex = mutex.handle;

        const WINBOOL ok = ::CloseHandle( hMutex );
        if( ok == FALSE )
        {
            PrintLastErrorMsg( "Failed to close Mutex" );
        }

        return ok != FALSE;
    }

    ZP_STATIC_ASSERT( sizeof( CriticalSection ) >= sizeof( CRITICAL_SECTION ) );

    CriticalSection Platform::CreateCriticalSection()
    {
        CriticalSection criticalSection {};
        LPCRITICAL_SECTION pCriticalSection = reinterpret_cast<LPCRITICAL_SECTION>( criticalSection.data );

        ::InitializeCriticalSection( pCriticalSection );

        return criticalSection;
    }

    void Platform::EnterCriticalSection( CriticalSection& criticalSection )
    {
        LPCRITICAL_SECTION pCriticalSection = reinterpret_cast<LPCRITICAL_SECTION>( criticalSection.data );
        ::EnterCriticalSection( pCriticalSection );
    }

    void Platform::LeaveCriticalSection( CriticalSection& criticalSection )
    {
        LPCRITICAL_SECTION pCriticalSection = reinterpret_cast<LPCRITICAL_SECTION>( criticalSection.data );
        ::LeaveCriticalSection( pCriticalSection );
    }

    void Platform::CloseCriticalSection( CriticalSection& criticalSection )
    {
        LPCRITICAL_SECTION pCriticalSection = reinterpret_cast<LPCRITICAL_SECTION>( criticalSection.data );
        ::DeleteCriticalSection( pCriticalSection );

        criticalSection = {};
    }

    ZP_STATIC_ASSERT( sizeof( ConditionVariable ) >= sizeof( CONDITION_VARIABLE ) );

    ConditionVariable Platform::CreateConditionVariable()
    {
        ConditionVariable conditionVariable {};

        PCONDITION_VARIABLE pConditionVariable = reinterpret_cast<PCONDITION_VARIABLE>( conditionVariable.data );
        ::InitializeConditionVariable( pConditionVariable );

        return conditionVariable;
    }

    void Platform::WaitConditionVariable( ConditionVariable& conditionVariable, CriticalSection& criticalSection, const zp_uint32_t timeout )
    {
        PCONDITION_VARIABLE pConditionVariable = reinterpret_cast<PCONDITION_VARIABLE>( conditionVariable.data );
        LPCRITICAL_SECTION pCriticalSection = reinterpret_cast<LPCRITICAL_SECTION>( criticalSection.data );

        ::SleepConditionVariableCS( pConditionVariable, pCriticalSection, timeout );
    }

    void Platform::NotifyOneConditionVariable( ConditionVariable& conditionVariable )
    {
        PCONDITION_VARIABLE pConditionVariable = reinterpret_cast<PCONDITION_VARIABLE>( conditionVariable.data );
        ::WakeConditionVariable( pConditionVariable );
    }

    void Platform::NotifyAllConditionVariable( ConditionVariable& conditionVariable )
    {
        PCONDITION_VARIABLE pConditionVariable = reinterpret_cast<PCONDITION_VARIABLE>( conditionVariable.data );
        ::WakeAllConditionVariable( pConditionVariable );
    }

    void Platform::CloseConditionVariable( ConditionVariable& conditionVariable )
    {
        PCONDITION_VARIABLE pConditionVariable = reinterpret_cast<PCONDITION_VARIABLE>( conditionVariable.data );
        ::CloseHandle( pConditionVariable );
    }

    zp_bool_t Platform::InitializeNetworking()
    {
        WSADATA wsaData {};
        const int result = ::WSAStartup( WINSOCK_VERSION, &wsaData );
        if( result != 0 )
        {
            PrintLastWSAErrorMsg( "Failed to start WSA" );
            return false;
        }

        return true;
    }

    void Platform::ShutdownNetworking()
    {
        WSACleanup();
    }

    Socket Platform::OpenSocket( const SocketDesc& desc )
    {
        int addressFamily = AF_INET;
        int socketType = SOCK_STREAM;
        int protocol = IPPROTO_TCP;
        DWORD flags = 0;

        // SOCKET openSocket = ::WSASocket( addressFamily, socketType, protocol, nullptr, 0, flags );
        SOCKET openSocket = ::socket( addressFamily, socketType, protocol );
        if( openSocket == INVALID_SOCKET )
        {
            PrintLastWSAErrorMsg( "Failed to open socket" );
        }
        else
        {
            sockaddr_in addr {
                .sin_family = static_cast<short>( addressFamily ),
                .sin_port = htons( desc.address.port ),
            };
            addr.sin_addr.s_addr = inet_addr( desc.address.addr );

            int result;

            switch( desc.socketDirection )
            {
                case SocketDirection::Connect:
                {
                    result = ::connect( openSocket, reinterpret_cast<SOCKADDR*>( &addr ), sizeof( addr ) );
                    if( result == SOCKET_ERROR )
                    {
                        PrintLastWSAErrorMsg( "Failed to connect socket" );
                    }
                }
                break;

                case SocketDirection::Listen:
                {
                    // int result = ::WSAConnect( openSocket, &addr, sizeof(sockaddr), nullptr, nullptr, nullptr, nullptr );
                    result = ::bind( openSocket, reinterpret_cast<SOCKADDR*>( &addr ), sizeof( addr ) );
                    if( result == SOCKET_ERROR )
                    {
                        PrintLastWSAErrorMsg( "Failed to bind socket" );

                        ::closesocket( openSocket );
                        openSocket = INVALID_SOCKET;
                    }
                    else
                    {
                        result = ::listen( openSocket, 0 );
                        if( result == SOCKET_ERROR )
                        {
                            PrintLastWSAErrorMsg( "Failed to listen socket" );
                            openSocket = INVALID_SOCKET;
                        }
                    }
                }
                break;

                default:
                    ZP_INVALID_CODE_PATH_MSG( "Unknown " ZP_NAMEOF( SocketDirection ) );
                    break;
            }
        }

        return { .handle = openSocket };
    }

    Socket Platform::AcceptSocket( const Socket socket )
    {
        ZP_ASSERT( socket.handle != ZP_INVALID_SOCKET );

        SOCKET acceptedSocket = ::accept( socket.handle, nullptr, nullptr );
        if( acceptedSocket == INVALID_SOCKET )
        {
            PrintLastWSAErrorMsg( "Failed to accept socket" );

            acceptedSocket = INVALID_SOCKET;
        }

        return { .handle = acceptedSocket };
    }

    zp_size_t Platform::ReceiveSocket( const Socket socket, void* dst, const zp_size_t dstSize )
    {
        ZP_ASSERT( socket.handle != ZP_INVALID_SOCKET );
        ZP_ASSERT( dstSize < zp_limit<int>::max() );

        constexpr int flags = MSG_PEEK;
        int result = ::recv( socket.handle, static_cast<char*>( dst ), static_cast<int>( dstSize ), flags );
        if( result == SOCKET_ERROR )
        {
            PrintLastWSAErrorMsg( "Failed to receive socket" );

            result = 0;
        }
        /*
                fd_set readSet;
                FD_ZERO( &readSet );
                FD_SET( socket.handle, &readSet );

                const int r = ::select( 0, nullptr, nullptr, 0, nullptr );
                if( r > 0 )
                {

                }
                else if( r == 0 )
                {

                }
                else
                {
                    PrintLastWSAErrorMsg( "" );
                }

                if( FD_ISSET( socket.handle, &readSet ) )
                {

                }
        */
        return result;
    }

    zp_size_t Platform::SendSocket( const Socket socket, const void* src, const zp_size_t srcSize )
    {
        ZP_ASSERT( socket.handle != ZP_INVALID_SOCKET );
        ZP_ASSERT( srcSize < zp_limit<int>::max() );

        constexpr int flags = 0;
        int result = ::send( socket.handle, static_cast<const char*>( src ), static_cast<int>( srcSize ), flags );
        if( result == SOCKET_ERROR )
        {
            PrintLastWSAErrorMsg( "Failed to send socket" );

            result = 0;
        }

        return result;
    }

    void Platform::CloseSocket( const Socket socket )
    {
        ZP_ASSERT( socket.handle != ZP_INVALID_SOCKET );

        const int result = ::closesocket( socket.handle );
        if( result == SOCKET_ERROR )
        {
            PrintLastWSAErrorMsg( "Failed to close socket" );
        }
    }

    zp_bool_t Platform::InitializeStackTrace()
    {
        zp_bool_t ok;

#if ZP_DEBUG
        const HANDLE process = ::GetCurrentProcess();

        constexpr DWORD flags = SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME | SYMOPT_LOAD_LINES;
        ::SymSetOptions( flags );

        const WINBOOL init = ::SymInitialize( process, nullptr, true ? TRUE : FALSE );
        ok = init != FALSE;

        ZP_ASSERT( ok );
#else
        ok = true;
#endif

        return ok;
    }

    void Platform::ShutdownStackTrace()
    {
#if ZP_DEBUG
        const HANDLE process = ::GetCurrentProcess();

        const WINBOOL ok = ::SymCleanup( process );
        ZP_ASSERT( ok );
#endif
    }

    void Platform::GetStackTrace( StackTrace& stackTrace, const zp_uint32_t framesToSkip )
    {
#if ZP_DEBUG
        DWORD hash {};
        const zp_size_t capturedFrames = ::RtlCaptureStackBackTrace( 1 + framesToSkip, kMaxStackTraceDepth, stackTrace.stack, &hash );
        stackTrace.length = capturedFrames;
        stackTrace.hash = hash;
#else
        stackTrace = {};
#endif
    }

    void Platform::StackTraceToString( const StackTrace& stackTrace, MutableString& string )
    {
#if ZP_DEBUG
        const HANDLE process = ::GetCurrentProcess();
        SYMBOL_INFO info {};

        for( void* addr : stackTrace.stack )
        {
            const WINBOOL ok = ::SymFromAddr( process, reinterpret_cast<DWORD64>( addr ), 0, &info );
            if( !ok )
            {
                PrintLastErrorMsg( "" );
                break;
            }

            string.append( info.Name, info.NameLen );
            string.append( '\n' );
        }
#endif
    }

    void Platform::DumpStackTrace( MutableString& string )
    {
#if ZP_DEBUG
        StackTrace stackTrace {};
        GetStackTrace( stackTrace, 1 );
        StackTraceToString( stackTrace, string );
#endif
    }

    zp_guid128_t Platform::GenerateGUID()
    {
        zp_uint32_t m3, m2, m1, m0;

        UUID uuid;
        ::UuidCreateSequential( &uuid );

        m3 = static_cast<zp_uint32_t>(uuid.Data1);
        m2 = static_cast<zp_uint32_t>(uuid.Data2 << 16) | uuid.Data3;
        m1 = uuid.Data4[ 0 ] << 24 | uuid.Data4[ 1 ] << 16 | uuid.Data4[ 2 ] << 8 | uuid.Data4[ 3 ];
        m0 = uuid.Data4[ 4 ] << 24 | uuid.Data4[ 5 ] << 16 | uuid.Data4[ 6 ] << 8 | uuid.Data4[ 7 ];

        const zp_guid128_t guid {
            .m32 = ( static_cast<zp_uint64_t>(m3) << 32 ) | m2,
            .m10 = ( static_cast<zp_uint64_t>(m1) << 32 ) | m0
        };

        return guid;
    }

    zp_guid128_t Platform::GenerateUniqueGUID()
    {
        zp_uint32_t m3, m2, m1, m0;

        UUID uuid;
        ::UuidCreate( &uuid );

        m3 = static_cast<zp_uint32_t>(uuid.Data1);
        m2 = static_cast<zp_uint32_t>(uuid.Data2 << 16) | uuid.Data3;
        m1 = uuid.Data4[ 0 ] << 24 | uuid.Data4[ 1 ] << 16 | uuid.Data4[ 2 ] << 8 | uuid.Data4[ 3 ];
        m0 = uuid.Data4[ 4 ] << 24 | uuid.Data4[ 5 ] << 16 | uuid.Data4[ 6 ] << 8 | uuid.Data4[ 7 ];

        const zp_guid128_t guid {
            .m32 = ( static_cast<zp_uint64_t>(m3) << 32 ) | m2,
            .m10 = ( static_cast<zp_uint64_t>(m1) << 32 ) | m0
        };

        return guid;
    }

} // namespace zp
