#include <ComponentBase.h>
#include <types.h>

#include <cstdint>
#include <string>

#include "FolderSyncAddIn.h"

#ifdef _WINDOWS
#pragma warning (disable : 4311 4302)
#endif

#ifdef _WINDOWS
#pragma warning (disable : 4311 4302)
static const wchar_t g_class_names[] = L"FolderSync";
#else
static const char16_t g_class_names[] = u"FolderSync";
#endif

const WCHAR_T *GetClassNames() {
#ifdef _WINDOWS
    return g_class_names;
#else
    return reinterpret_cast<const WCHAR_T *>(g_class_names);
#endif
}

long GetClassObject(const WCHAR_T *clsName, IComponentBase **pInterface) {
    if (!*pInterface) {
#ifdef _WINDOWS
        if (clsName != nullptr && std::wstring(clsName) == L"FolderSync") {
#else
        auto cls_name = std::u16string(reinterpret_cast<const char16_t *>(clsName));
        if (cls_name == u"FolderSync") {
#endif
            *pInterface = new FolderSyncAddIn;
        }
        return static_cast<long>(reinterpret_cast<intptr_t>(*pInterface));
    }
    return 0;
}

long DestroyObject(IComponentBase **pInterface) {
    if (!*pInterface) {
        return -1;
    }

    delete *pInterface;
    *pInterface = nullptr;
    return 0;
}

AppCapabilities SetPlatformCapabilities(const AppCapabilities capabilities) {
    return eAppCapabilitiesLast;
}
