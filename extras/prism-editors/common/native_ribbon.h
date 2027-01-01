#pragma once
#include <windows.h>
#include <objbase.h>
#include <propsys.h>
#include <propvarutil.h>
#include "../wordpad/writer_ribbon_ids.h"

// Minimal COM declarations matching Windows SDK uiribbon.h
enum UI_VIEWTYPE { UI_VIEWTYPE_RIBBON = 1 };
enum UI_VIEWVERB { UI_VIEWVERB_CREATE = 0, UI_VIEWVERB_DESTROY = 1, UI_VIEWVERB_SIZE = 2, UI_VIEWVERB_ERROR = 3 };
enum UI_EXECUTIONVERB { UI_EXECUTIONVERB_EXECUTE = 0, UI_EXECUTIONVERB_PREVIEW = 1, UI_EXECUTIONVERB_CANCELPREVIEW = 2 };
enum UI_COMMANDTYPE { UI_COMMANDTYPE_UNKNOWN = 0 };
enum UI_INVALIDATIONS { UI_INVALIDATIONS_STATE = 1, UI_INVALIDATIONS_VALUE = 2, UI_INVALIDATIONS_PROPERTY = 4, UI_INVALIDATIONS_ALLPROPERTIES = 8 };

static const CLSID CLSID_PrismUIRibbonFramework = { 0x926749fa, 0x2615, 0x4987, { 0x88, 0x45, 0xc3, 0x3e, 0x65, 0xf2, 0xb9, 0x57 } };
static const IID IID_PrismIUIFramework = { 0xf4f0385d, 0x6872, 0x43a8, { 0xad, 0x09, 0x4c, 0x33, 0x9c, 0xb3, 0xf5, 0xc5 } };
static const IID IID_PrismIUIApplication = { 0xd428903c, 0x729a, 0x491d, { 0x91, 0x0d, 0x68, 0x2a, 0x08, 0xff, 0x25, 0x22 } };
static const IID IID_PrismIUICommandHandler = { 0x75ae0a2d, 0xdc03, 0x4c9f, { 0x88, 0x83, 0x06, 0x96, 0x60, 0xd0, 0xbe, 0xb6 } };
static const IID IID_PrismIUIRibbon = { 0x803982ab, 0x370a, 0x4f7e, { 0xa9, 0xe7, 0x87, 0x84, 0x03, 0x6a, 0x6e, 0x26 } };

struct IPrismUICommandHandler : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Execute(UINT32 commandId, UI_EXECUTIONVERB verb, const PROPERTYKEY* key, const PROPVARIANT* currentValue, void* commandExecutionProperties) = 0;
    virtual HRESULT STDMETHODCALLTYPE UpdateProperty(UINT32 commandId, REFPROPERTYKEY key, const PROPVARIANT* currentValue, PROPVARIANT* newValue) = 0;
};

struct IPrismIUIApplication : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE OnViewChanged(UINT32 viewId, UI_VIEWTYPE typeID, IUnknown* view, UI_VIEWVERB verb, INT32 uReasonCode) = 0;
    virtual HRESULT STDMETHODCALLTYPE OnCreateUICommand(UINT32 commandId, UI_COMMANDTYPE typeID, IPrismUICommandHandler** commandHandler) = 0;
    virtual HRESULT STDMETHODCALLTYPE OnDestroyUICommand(UINT32 commandId, UI_COMMANDTYPE typeID, IPrismUICommandHandler* commandHandler) = 0;
};

struct IPrismIUIRibbon : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetHeight(UINT32* cy) = 0;
    virtual HRESULT STDMETHODCALLTYPE LoadSettingsFromStream(IStream* pStream) = 0;
    virtual HRESULT STDMETHODCALLTYPE SaveSettingsToStream(IStream* pStream) = 0;
};

struct IPrismIUIFramework : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Initialize(HWND frameWnd, IPrismIUIApplication* application) = 0;
    virtual HRESULT STDMETHODCALLTYPE Destroy() = 0;
    virtual HRESULT STDMETHODCALLTYPE LoadUI(HINSTANCE instance, LPCWSTR resourceName) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetView(UINT32 viewId, REFIID riid, void** ppv) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetUICommandProperty(UINT32 commandId, REFPROPERTYKEY key, PROPVARIANT* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetUICommandProperty(UINT32 commandId, REFPROPERTYKEY key, REFPROPVARIANT value) = 0;
    virtual HRESULT STDMETHODCALLTYPE InvalidateUICommand(UINT32 commandId, UI_INVALIDATIONS flags, const PROPERTYKEY* key) = 0;
    virtual HRESULT STDMETHODCALLTYPE FlushPendingInvalidations() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetModes(INT32 iModes) = 0;
};

class NativeRibbonHost : public IPrismIUIApplication, public IPrismUICommandHandler {
public:
    HWND hwndParent = nullptr;
    IPrismIUIFramework* pFramework = nullptr;
    UINT32 ribbonHeight = 0;
    bool active = false;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == IID_PrismIUIApplication) {
            *ppv = static_cast<IPrismIUIApplication*>(this);
            return S_OK;
        }
        if (riid == IID_PrismIUICommandHandler) {
            *ppv = static_cast<IPrismUICommandHandler*>(this);
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }

    HRESULT STDMETHODCALLTYPE OnViewChanged(UINT32, UI_VIEWTYPE typeID, IUnknown* view, UI_VIEWVERB verb, INT32) override {
        if (typeID == UI_VIEWTYPE_RIBBON) {
            if (verb == UI_VIEWVERB_CREATE || verb == UI_VIEWVERB_SIZE) {
                IPrismIUIRibbon* pRib = nullptr;
                if (view && SUCCEEDED(view->QueryInterface(IID_PrismIUIRibbon, reinterpret_cast<void**>(&pRib)))) {
                    pRib->GetHeight(&ribbonHeight);
                    pRib->Release();
                }
                if (hwndParent) PostMessageW(hwndParent, WM_SIZE, 0, 0);
            } else if (verb == UI_VIEWVERB_DESTROY) {
                ribbonHeight = 0;
            }
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnCreateUICommand(UINT32, UI_COMMANDTYPE, IPrismUICommandHandler** handler) override {
        *handler = static_cast<IPrismUICommandHandler*>(this);
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE OnDestroyUICommand(UINT32, UI_COMMANDTYPE, IPrismUICommandHandler*) override {
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Execute(UINT32 commandId, UI_EXECUTIONVERB verb, const PROPERTYKEY*, const PROPVARIANT*, void*) override {
        if (verb == UI_EXECUTIONVERB_EXECUTE && hwndParent) {
            PostMessageW(hwndParent, WM_COMMAND, MAKEWPARAM(commandId, 0), 0);
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE UpdateProperty(UINT32, REFPROPERTYKEY, const PROPVARIANT*, PROPVARIANT*) override {
        return E_NOTIMPL;
    }

    bool TryInit(HWND hwnd, HINSTANCE hInst) {
        hwndParent = hwnd;
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(CoCreateInstance(CLSID_PrismUIRibbonFramework, nullptr, CLSCTX_INPROC_SERVER,
                                    IID_PrismIUIFramework, reinterpret_cast<void**>(&pFramework))) || !pFramework) {
            return false;
        }
        if (FAILED(pFramework->Initialize(hwnd, this))) {
            pFramework->Release();
            pFramework = nullptr;
            return false;
        }
        if (FAILED(pFramework->LoadUI(hInst, L"APPLICATION_RIBBON"))) {
            pFramework->Destroy();
            pFramework->Release();
            pFramework = nullptr;
            return false;
        }
        active = true;
        return true;
    }

    void Shutdown() {
        if (pFramework) {
            pFramework->Destroy();
            pFramework->Release();
            pFramework = nullptr;
        }
        active = false;
        ribbonHeight = 0;
    }
};

