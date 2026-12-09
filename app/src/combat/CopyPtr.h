#pragma once

#include <cstddef>
#include <memory>

// Owns one object like unique_ptr, but copying it copies the object, so whatever holds it can be copied whole
template<typename T>
class CopyPtr
{
public:
    CopyPtr() = default;
    CopyPtr(std::nullptr_t) {}
    CopyPtr(std::unique_ptr<T> pObject) : mpObject(std::move(pObject)) {}
    CopyPtr(const CopyPtr& other) : mpObject(other.mpObject ? std::make_unique<T>(*other.mpObject) : nullptr) {}
    CopyPtr(CopyPtr&&) noexcept = default;

    CopyPtr& operator=(const CopyPtr& other)
    {
        if (this != &other)
        {
            mpObject = other.mpObject ? std::make_unique<T>(*other.mpObject) : nullptr;
        }
        return *this;
    }

    CopyPtr& operator=(CopyPtr&&) noexcept = default;

    CopyPtr& operator=(std::unique_ptr<T> pObject)
    {
        mpObject = std::move(pObject);
        return *this;
    }

    T& operator*() const { return *mpObject; }
    T* operator->() const { return mpObject.get(); }
    T* get() const { return mpObject.get(); }
    void reset() { mpObject.reset(); }
    bool operator==(std::nullptr_t) const { return mpObject == nullptr; }
    bool operator!=(std::nullptr_t) const { return mpObject != nullptr; }
    explicit operator bool() const { return mpObject != nullptr; }

private:
    std::unique_ptr<T> mpObject;
};
