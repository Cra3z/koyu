#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <latch>
#include <string>
#include <thread>

#include <windows.h>
#include <commctrl.h>

namespace koyu::test_support {
    inline constexpr int k_id_button_click = 1001;
    inline constexpr int k_id_check_enable = 1002;
    inline constexpr int k_id_edit_single = 1003;
    inline constexpr int k_id_combo_items = 1004;
    inline constexpr int k_id_list_items = 1005;
    inline constexpr int k_id_slider_range = 1006;
    inline constexpr int k_id_edit_multi = 1007;
    inline constexpr int k_id_static_status = 1008;
    inline constexpr int k_id_button_delayed = 1009;

    inline constexpr UINT k_msg_add_delayed_button = WM_APP + 1;

    class win32_test_app {
    public:
        explicit win32_test_app(std::wstring title = L"koyu Test Harness") : title_(std::move(title)) {
            std::latch ready{1};
            ui_thread_ = std::thread([this, &ready]() { run_ui_thread(ready); });
            ready.wait();
        }

        win32_test_app(const win32_test_app&) = delete;

        win32_test_app(win32_test_app&&) = delete;

    public:
        ~win32_test_app() noexcept {
            close();
        }

    public:
        auto operator=(const win32_test_app&) -> win32_test_app& = delete;

        auto operator=(win32_test_app&&) -> win32_test_app& = delete;

    public:
        auto close() noexcept -> void {
            if (hwnd_ != nullptr) {
                ::PostMessageW(hwnd_, WM_CLOSE, 0, 0);
            }
            if (ui_thread_.joinable()) {
                ui_thread_.join();
            }
            hwnd_ = nullptr;
        }

        [[nodiscard]] auto hwnd() const noexcept -> std::uintptr_t {
            return reinterpret_cast<std::uintptr_t>(hwnd_);
        }

        [[nodiscard]] auto native_hwnd() const noexcept -> HWND {
            return hwnd_;
        }

        [[nodiscard]] auto click_count() const noexcept -> int {
            return click_count_.load(std::memory_order_acquire);
        }

        auto schedule_delayed_button(std::chrono::milliseconds delay) -> void {
            std::thread([target = hwnd_, delay]() {
                std::this_thread::sleep_for(delay);
                if (target != nullptr && ::IsWindow(target) != FALSE) {
                    ::PostMessageW(target, k_msg_add_delayed_button, 0, 0);
                }
            }).detach();
        }

    private:
        static auto CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) -> LRESULT {
            auto* self = reinterpret_cast<win32_test_app*>(::GetWindowLongPtrW(hwnd, GWLP_USERDATA));
            if (msg == WM_NCCREATE) {
                const auto* create_struct = reinterpret_cast<const CREATESTRUCTW*>(lparam);
                self = static_cast<win32_test_app*>(create_struct->lpCreateParams);
                ::SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
                return ::DefWindowProcW(hwnd, msg, wparam, lparam);
            }
            if (self == nullptr) {
                return ::DefWindowProcW(hwnd, msg, wparam, lparam);
            }

            switch (msg) {
                case WM_COMMAND:
                    if (LOWORD(wparam) == k_id_button_click && HIWORD(wparam) == BN_CLICKED) {
                        const int count = self->click_count_.fetch_add(1, std::memory_order_acq_rel) + 1;
                        const std::wstring text = L"Status: Clicked " + std::to_wstring(count);
                        if (self->status_hwnd_ != nullptr) {
                            ::SetWindowTextW(self->status_hwnd_, text.c_str());
                        }
                        return 0;
                    }
                    break;
                case k_msg_add_delayed_button:
                    if (self->delayed_btn_hwnd_ == nullptr) {
                        self->delayed_btn_hwnd_ = ::CreateWindowExW(
                            0,
                            L"BUTTON",
                            L"Delayed Action",
                            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                            360,
                            20,
                            130,
                            32,
                            hwnd,
                            reinterpret_cast<HMENU>(static_cast<std::intptr_t>(k_id_button_delayed)),
                            ::GetModuleHandleW(nullptr),
                            nullptr
                        );
                    }
                    return 0;
                case WM_DESTROY:
                    ::PostQuitMessage(0);
                    return 0;
                default:
                    break;
            }
            return ::DefWindowProcW(hwnd, msg, wparam, lparam);
        }

        auto run_ui_thread(std::latch& ready) -> void {
            INITCOMMONCONTROLSEX icc{};
            icc.dwSize = sizeof(icc);
            icc.dwICC = ICC_STANDARD_CLASSES | ICC_BAR_CLASSES;
            ::InitCommonControlsEx(&icc);

            HINSTANCE hinst = ::GetModuleHandleW(nullptr);
            constexpr wchar_t k_class_name[] = L"KoyuTestHarnessWindowClass";

            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = &win32_test_app::wnd_proc;
            wc.hInstance = hinst;
            wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
            wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
            wc.lpszClassName = k_class_name;
            ::RegisterClassExW(&wc);

            HWND hwnd = ::CreateWindowExW(
                0,
                k_class_name,
                title_.c_str(),
                WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                100,
                100,
                560,
                460,
                nullptr,
                nullptr,
                hinst,
                this
            );

            if (hwnd != nullptr) {
                ::CreateWindowExW(
                    0,
                    L"BUTTON",
                    L"Click Me",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                    20,
                    20,
                    120,
                    32,
                    hwnd,
                    reinterpret_cast<HMENU>(static_cast<std::intptr_t>(k_id_button_click)),
                    hinst,
                    nullptr
                );

                ::CreateWindowExW(
                    0,
                    L"BUTTON",
                    L"Enable Feature",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                    160,
                    24,
                    160,
                    24,
                    hwnd,
                    reinterpret_cast<HMENU>(static_cast<std::intptr_t>(k_id_check_enable)),
                    hinst,
                    nullptr
                );

                ::CreateWindowExW(
                    WS_EX_CLIENTEDGE,
                    L"EDIT",
                    L"hello koyu",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | ES_AUTOHSCROLL,
                    20,
                    70,
                    260,
                    28,
                    hwnd,
                    reinterpret_cast<HMENU>(static_cast<std::intptr_t>(k_id_edit_single)),
                    hinst,
                    nullptr
                );

                HWND combo = ::CreateWindowExW(
                    0,
                    L"COMBOBOX",
                    L"Options",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                    300,
                    70,
                    180,
                    140,
                    hwnd,
                    reinterpret_cast<HMENU>(static_cast<std::intptr_t>(k_id_combo_items)),
                    hinst,
                    nullptr
                );
                if (combo != nullptr) {
                    ::SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Alpha"));
                    ::SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Beta"));
                    ::SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Gamma"));
                    ::SendMessageW(combo, CB_SETCURSEL, 0, 0);
                }

                HWND list = ::CreateWindowExW(
                    WS_EX_CLIENTEDGE,
                    L"LISTBOX",
                    L"Items",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | LBS_NOTIFY | LBS_EXTENDEDSEL | WS_VSCROLL,
                    20,
                    115,
                    200,
                    110,
                    hwnd,
                    reinterpret_cast<HMENU>(static_cast<std::intptr_t>(k_id_list_items)),
                    hinst,
                    nullptr
                );
                if (list != nullptr) {
                    ::SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Item 1"));
                    ::SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Item 2"));
                    ::SendMessageW(list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Item 3"));
                }

                HWND slider = ::CreateWindowExW(
                    0,
                    TRACKBAR_CLASSW,
                    L"Volume",
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_HORZ | TBS_AUTOTICKS,
                    240,
                    120,
                    240,
                    36,
                    hwnd,
                    reinterpret_cast<HMENU>(static_cast<std::intptr_t>(k_id_slider_range)),
                    hinst,
                    nullptr
                );
                if (slider != nullptr) {
                    ::SendMessageW(slider, TBM_SETRANGE, TRUE, MAKELONG(0, 100));
                    ::SendMessageW(slider, TBM_SETPOS, TRUE, 25);
                }

                status_hwnd_ = ::CreateWindowExW(
                    0,
                    L"STATIC",
                    L"Status: Ready",
                    WS_CHILD | WS_VISIBLE,
                    240,
                    175,
                    240,
                    28,
                    hwnd,
                    reinterpret_cast<HMENU>(static_cast<std::intptr_t>(k_id_static_status)),
                    hinst,
                    nullptr
                );

                std::wstring multi_text;
                for (int i = 1; i <= 40; ++i) {
                    multi_text += L"Line " + std::to_wstring(i) + L" — koyu multiline text\r\n";
                }
                ::CreateWindowExW(
                    WS_EX_CLIENTEDGE,
                    L"EDIT",
                    multi_text.c_str(),
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL,
                    20,
                    240,
                    490,
                    150,
                    hwnd,
                    reinterpret_cast<HMENU>(static_cast<std::intptr_t>(k_id_edit_multi)),
                    hinst,
                    nullptr
                );

                ::ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                ::UpdateWindow(hwnd);
            }

            hwnd_ = hwnd;
            ready.count_down();

            MSG msg{};
            while (::GetMessageW(&msg, nullptr, 0, 0) > 0) {
                ::TranslateMessage(&msg);
                ::DispatchMessageW(&msg);
            }
        }

    private:
        std::wstring title_;
        HWND hwnd_ = nullptr;
        HWND status_hwnd_ = nullptr;
        HWND delayed_btn_hwnd_ = nullptr;
        std::atomic<int> click_count_{0};
        std::thread ui_thread_;
    };
} // namespace koyu::test_support
