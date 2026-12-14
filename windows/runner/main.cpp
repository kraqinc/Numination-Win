#include <flutter/dart_project.h>
#include <flutter/flutter_view_controller.h>
#include <windows.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "app_links/app_links_plugin_c_api.h"
#include "flutter_window.h"
#include "utils.h"

namespace {

bool SetRegistryString(HKEY key, const wchar_t* value_name,
                       const std::wstring& value) {
  const DWORD byte_count =
      static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t));
  return RegSetValueExW(
             key, value_name, 0, REG_SZ,
             reinterpret_cast<const BYTE*>(value.c_str()), byte_count) ==
         ERROR_SUCCESS;
}

// The Windows build is distributed as a ZIP rather than an MSIX package.
// Register the custom URI scheme for the current user without admin rights.
void RegisterNuminationProtocol() {
  std::vector<wchar_t> executable_path(32768);
  const DWORD path_length = GetModuleFileNameW(
      nullptr, executable_path.data(),
      static_cast<DWORD>(executable_path.size()));
  if (path_length == 0 || path_length >= executable_path.size()) {
    return;
  }

  const std::wstring executable(executable_path.data(), path_length);
  const std::wstring command = L"\"" + executable + L"\" \"%1\"";

  HKEY protocol_key = nullptr;
  if (RegCreateKeyExW(
          HKEY_CURRENT_USER, L"Software\\Classes\\numination", 0, nullptr,
          REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr, &protocol_key,
          nullptr) != ERROR_SUCCESS) {
    return;
  }

  SetRegistryString(protocol_key, nullptr, L"URL:Numination Protocol");
  SetRegistryString(protocol_key, L"URL Protocol", L"");
  RegCloseKey(protocol_key);

  HKEY command_key = nullptr;
  if (RegCreateKeyExW(
          HKEY_CURRENT_USER,
          L"Software\\Classes\\numination\\shell\\open\\command", 0,
          nullptr, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, nullptr,
          &command_key, nullptr) == ERROR_SUCCESS) {
    SetRegistryString(command_key, nullptr, command);
    RegCloseKey(command_key);
  }
}

}  // namespace

int APIENTRY wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE prev,
                      _In_ wchar_t *command_line, _In_ int show_command) {
  RegisterNuminationProtocol();

  // Forward incoming deep links to the already running instance.
  if (SendAppLinkToInstance()) {
    return EXIT_SUCCESS;
  }

  // Attach to console when present (e.g., 'flutter run') or create a
  // new console when running with a debugger.
  if (!::AttachConsole(ATTACH_PARENT_PROCESS) && ::IsDebuggerPresent()) {
    CreateAndAttachConsole();
  }

  // Initialize COM, so that it is available for use in the library and/or
  // plugins.
  ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  flutter::DartProject project(L"data");

  std::vector<std::string> command_line_arguments =
      GetCommandLineArguments();

  project.set_dart_entrypoint_arguments(std::move(command_line_arguments));

  FlutterWindow window(project);
  Win32Window::Point origin(10, 10);
  Win32Window::Size size(1280, 720);
  if (!window.Create(L"numination", origin, size)) {
    return EXIT_FAILURE;
  }
  window.SetQuitOnClose(true);

  ::MSG msg;
  while (::GetMessage(&msg, nullptr, 0, 0)) {
    ::TranslateMessage(&msg);
    ::DispatchMessage(&msg);
  }

  ::CoUninitialize();
  return EXIT_SUCCESS;
}
