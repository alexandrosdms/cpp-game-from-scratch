#include "window.h"

#include <cstdint>
#include <print>

#include <Windows.h>
#include <gl/gl.h>

#include "third_party/opengl/wglext.h"

#include "auto_release.h"
#include "error.h"

#pragma comment(lib, "opengl32.lib")

namespace {

PFNWGLCHOOSEPIXELFORMATARBPROC wglChoosePixelFormatARB{};
PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB{};

auto g_running = true;

auto CALLBACK window_proc(HWND hWnd, UINT Msg, WPARAM wParam,
                          LPARAM lParam) -> LRESULT {
  switch (Msg) {
  case WM_CLOSE:
    g_running = false;
    break;
  case WM_KEYDOWN:
    std::println("key down");
    break;
  }

  return ::DefWindowProc(hWnd, Msg, wParam, lParam);
}

template <class T>
auto resolve_wgl_function(T &function, const std::string &name) -> void {
  const auto address = ::wglGetProcAddress(name.c_str());
  game::ensure(address != nullptr, "could not resolve {}", name);

  function = reinterpret_cast<T>(address);
}

auto resolve_wgl_functions(HINSTANCE instance) -> void {
  auto wc = ::WNDCLASS{.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC,
                       .lpfnWndProc = ::DefWindowProc,
                       .hInstance = instance,
                       .lpszClassName = "dummy window"};

  game::ensure(::RegisterClassA(&wc) != 0, "could not register dummy window");

  auto dummy_window = game::AutoRelease<::HWND>{
      ::CreateWindowExA(0, wc.lpszClassName, wc.lpszClassName, 0, CW_USEDEFAULT,
                        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, 0, 0,
                        wc.hInstance, 0),
      ::DestroyWindow};

  game::ensure(dummy_window, "could not create dummy window");

  auto dc =
      game::AutoRelease<::HDC>{::GetDC(dummy_window), [&dummy_window](auto dc) {
                                 ::ReleaseDC(dummy_window, dc);
                               }};

  game::ensure(dc, "could not create dummy dc");

  auto pfd = ::PIXELFORMATDESCRIPTOR{
      .nSize = sizeof(::PIXELFORMATDESCRIPTOR),
      .nVersion = 1,
      .dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
      .iPixelType = PFD_TYPE_RGBA,
      .cColorBits = 32,
      .cAlphaBits = 8,
      .cDepthBits = 24,
      .cStencilBits = 8,
      .iLayerType = PFD_MAIN_PLANE};

  auto pixel_format = ::ChoosePixelFormat(dc, &pfd);
  game::ensure(pixel_format != 0, "failed to choose pixel format");

  game::ensure(::SetPixelFormat(dc, pixel_format, &pfd) == TRUE,
               "failed to set pixel format");

  const auto context =
      game::AutoRelease<HGLRC>{::wglCreateContext(dc), ::wglDeleteContext};

  game::ensure(context, "failed to create wgl context");

  game::ensure(::wglMakeCurrent(dc, context) == TRUE,
               "could not make current context");

  resolve_wgl_function(wglCreateContextAttribsARB,
                       "wglCreateContextAttribsARB");
  resolve_wgl_function(wglChoosePixelFormatARB, "wglChoosePixelFormatARB");

  game::ensure(::wglMakeCurrent(dc, 0) == TRUE, "could not unbind context");
}

auto init_opengl(HDC dc) -> void {
  int pixel_format_attribs[]{WGL_DRAW_TO_WINDOW_ARB,
                             GL_TRUE,
                             WGL_SUPPORT_OPENGL_ARB,
                             GL_TRUE,
                             WGL_DOUBLE_BUFFER_ARB,
                             GL_TRUE,
                             WGL_ACCELERATION_ARB,
                             WGL_FULL_ACCELERATION_ARB,
                             WGL_PIXEL_TYPE_ARB,
                             WGL_TYPE_RGBA_ARB,
                             WGL_COLOR_BITS_ARB,
                             32,
                             WGL_DEPTH_BITS_ARB,
                             24,
                             WGL_STENCIL_BITS_ARB,
                             8,
                             0};

  auto pixel_format = 0;
  auto num_formats = UINT{};

  ::wglChoosePixelFormatARB(dc, pixel_format_attribs, 0, 1, &pixel_format,
                            &num_formats);
  game::ensure(num_formats != 0u, "failed to choose a pixel format");

  auto pfd = ::PIXELFORMATDESCRIPTOR{};
  game::ensure(::DescribePixelFormat(dc, pixel_format, sizeof(pfd), &pfd) != 0,
               "failed to describe pixel format");
  game::ensure(::SetPixelFormat(dc, pixel_format, &pfd) == TRUE,
               "failed to set pixel format");

  int gl_attribs[]{
      WGL_CONTEXT_MAJOR_VERSION_ARB,
      4,
      WGL_CONTEXT_MINOR_VERSION_ARB,
      6,
      WGL_CONTEXT_PROFILE_MASK_ARB,
      WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
      0,
  };

  auto context = ::wglCreateContextAttribsARB(dc, 0, gl_attribs);
  game::ensure(context != nullptr, "failed to create wgl context");

  game::ensure(::wglMakeCurrent(dc, context) == TRUE,
               "failed to make current context");
}
} // namespace

namespace game {
Window::Window(std::uint32_t width, std::uint32_t heihgt)
    : window_({}), dc_({}), wc_({}) {

  wc_ = {
      .style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC,
      .lpfnWndProc = window_proc,
      .hInstance = ::GetModuleHandleA(nullptr),
      .lpszClassName = "window class",
  };

  ensure(::RegisterClassA(&wc_) != 0, "failed to register class");

  ::RECT rect{.left = {},
              .top = {},
              .right = static_cast<int>(width),
              .bottom = static_cast<int>(heihgt)};

  ensure(::AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, false) != 0,
         "failed to resize window");

  window_ = {::CreateWindowExA(0, wc_.lpszClassName, "game window",
                               WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                               CW_USEDEFAULT, rect.right - rect.left,
                               rect.bottom - rect.top, nullptr, nullptr,
                               wc_.hInstance, nullptr),
             ::DestroyWindow};

  dc_ = game::AutoRelease<::HDC>{::GetDC(window_),
                                 [this](auto dc) { ::ReleaseDC(window_, dc); }};

  ::ShowWindow(window_, SW_SHOW);
  ::UpdateWindow(window_);

  resolve_wgl_functions(wc_.hInstance);
  init_opengl(dc_);
}

auto Window::running() const -> bool {
  auto message = ::MSG{};

  while (::PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE) != 0) {
    ::TranslateMessage(&message);
    ::DispatchMessageA(&message);
  }

  static auto b = 1.0f;
  static auto delta = -0.01f;

  b += delta;
  if ((b <= 0.0f) || (b >= 1.0f)) {
    delta *= -1.0f;
  }

  ::glClearColor(0.0f, 0.5f, b, 1.0f);

  ::glClear(GL_COLOR_BUFFER_BIT);
  ::SwapBuffers(dc_);

  return g_running;
}

} // namespace game
