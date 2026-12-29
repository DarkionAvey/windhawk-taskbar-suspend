#pragma once
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.Xaml.Interop.h>
#include <algorithm>
#include <vector>

namespace MenuSmoke {
using winrt::Windows::Foundation::IInspectable;
using winrt::Windows::UI::Xaml::Interop::IBindableVector;

// What Platform::Collections::Vector offers to a caller that does not know the
// item type.
struct List : winrt::implements<List, IInspectable, IBindableVector, winrt::Windows::UI::Xaml::Interop::IBindableIterable> {
    uint32_t Size() const { return uint32_t(items.size()); }
    IInspectable GetAt(uint32_t index) const {
        if (index >= items.size()) throw winrt::hresult_out_of_bounds();
        return items[index];
    }
    bool IndexOf(const IInspectable& value, uint32_t& index) const {
        index = uint32_t(std::ranges::find(items, value) - items.begin());
        return index < items.size();
    }
    void InsertAt(uint32_t index, const IInspectable& value) {
        if (index > items.size()) throw winrt::hresult_out_of_bounds();
        items.insert(items.begin() + index, value);
    }
    void RemoveAt(uint32_t index) { items.erase(items.begin() + index); }
    void Append(const IInspectable& value) { items.push_back(value); }
    void SetAt(uint32_t, const IInspectable&) { throw winrt::hresult_not_implemented(); }
    void RemoveAtEnd() { throw winrt::hresult_not_implemented(); }
    void Clear() { throw winrt::hresult_not_implemented(); }
    winrt::Windows::UI::Xaml::Interop::IBindableVectorView GetView() const { throw winrt::hresult_not_implemented(); }
    winrt::Windows::UI::Xaml::Interop::IBindableIterator First() const { throw winrt::hresult_not_implemented(); }
    std::vector<IInspectable> items;
};

}  // namespace MenuSmoke
