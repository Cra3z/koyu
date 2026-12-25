#pragma once

#include <cstdint>
#include <string_view>
#include <utility>

#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <roapi.h>
#include <UIAutomation.h>
#include <winstring.h>
#include <wil/com.h>
#include <wil/resource.h>

#include <koyu/error.hpp>

namespace koyu::detail {
    inline auto check_hr(HRESULT hr, std::string_view context) -> void {
        if (FAILED(hr)) {
            throw_hresult(static_cast<std::int32_t>(hr), context);
        }
    }

    class unique_variant {
    public:
        unique_variant() noexcept {
            ::VariantInit(&value_);
        }

        unique_variant(const unique_variant&) = delete;

        unique_variant(unique_variant&& other) noexcept : value_(other.value_) {
            ::VariantInit(&other.value_);
        }

    public:
        ~unique_variant() noexcept {
            reset();
        }

    public:
        auto operator=(const unique_variant&) -> unique_variant& = delete;

        auto operator=(unique_variant&& other) noexcept -> unique_variant& {
            if (this != &other) {
                reset();
                value_ = other.value_;
                ::VariantInit(&other.value_);
            }
            return *this;
        }

    public:
        auto reset() noexcept -> void {
            ::VariantClear(&value_);
        }

        [[nodiscard]] auto put() noexcept -> VARIANT* {
            reset();
            return &value_;
        }

        [[nodiscard]] auto get() noexcept -> VARIANT& {
            return value_;
        }

        [[nodiscard]] auto get() const noexcept -> const VARIANT& {
            return value_;
        }

    private:
        VARIANT value_{};
    };

    class unique_safearray {
    public:
        unique_safearray() noexcept = default;

        explicit unique_safearray(SAFEARRAY* ptr) noexcept : ptr_(ptr) {
        }

        unique_safearray(const unique_safearray&) = delete;

        unique_safearray(unique_safearray&& other) noexcept : ptr_(std::exchange(other.ptr_, nullptr)) {
        }

    public:
        ~unique_safearray() noexcept {
            reset();
        }

    public:
        auto operator=(const unique_safearray&) -> unique_safearray& = delete;

        auto operator=(unique_safearray&& other) noexcept -> unique_safearray& {
            if (this != &other) {
                reset();
                ptr_ = std::exchange(other.ptr_, nullptr);
            }
            return *this;
        }

        [[nodiscard]] explicit operator bool() const noexcept {
            return ptr_ != nullptr;
        }

    public:
        auto reset(SAFEARRAY* ptr = nullptr) noexcept -> void {
            if (ptr_ != nullptr) {
                ::SafeArrayDestroy(ptr_);
            }
            ptr_ = ptr;
        }

        [[nodiscard]] auto put() noexcept -> SAFEARRAY** {
            reset();
            return &ptr_;
        }

        [[nodiscard]] auto get() const noexcept -> SAFEARRAY* {
            return ptr_;
        }

    private:
        SAFEARRAY* ptr_ = nullptr;
    };

    class unique_hstring {
    public:
        unique_hstring() noexcept = default;

        explicit unique_hstring(HSTRING value) noexcept : value_(value) {
        }

        unique_hstring(const unique_hstring&) = delete;

        unique_hstring(unique_hstring&& other) noexcept : value_(std::exchange(other.value_, nullptr)) {
        }

    public:
        ~unique_hstring() noexcept {
            reset();
        }

    public:
        auto operator=(const unique_hstring&) -> unique_hstring& = delete;

        auto operator=(unique_hstring&& other) noexcept -> unique_hstring& {
            if (this != &other) {
                reset();
                value_ = std::exchange(other.value_, nullptr);
            }
            return *this;
        }

        [[nodiscard]] explicit operator bool() const noexcept {
            return value_ != nullptr;
        }

    public:
        auto reset(HSTRING value = nullptr) noexcept -> void {
            if (value_ != nullptr) {
                ::WindowsDeleteString(value_);
            }
            value_ = value;
        }

        [[nodiscard]] auto put() noexcept -> HSTRING* {
            reset();
            return &value_;
        }

        [[nodiscard]] auto get() const noexcept -> HSTRING {
            return value_;
        }

    private:
        HSTRING value_ = nullptr;
    };
} // namespace koyu::detail
