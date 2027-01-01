#pragma once
#include <windows.h>
#include <objbase.h>
#include <propsys.h>
#include <propvarutil.h>
#include <richedit.h>
#include "../wordpad/writer_ribbon_ids.h"

enum UI_VIEWTYPE { UI_VIEWTYPE_RIBBON = 1 };
enum UI_VIEWVERB { UI_VIEWVERB_CREATE = 0, UI_VIEWVERB_DESTROY = 1, UI_VIEWVERB_SIZE = 2, UI_VIEWVERB_ERROR = 3 };
enum UI_EXECUTIONVERB { UI_EXECUTIONVERB_EXECUTE = 0, UI_EXECUTIONVERB_PREVIEW = 1, UI_EXECUTIONVERB_CANCELPREVIEW = 2 };
enum UI_COMMANDTYPE { UI_COMMANDTYPE_UNKNOWN = 0 };
enum UI_INVALIDATIONS { UI_INVALIDATIONS_STATE = 1, UI_INVALIDATIONS_VALUE = 2, UI_INVALIDATIONS_PROPERTY = 4, UI_INVALIDATIONS_ALLPROPERTIES = 8 };
enum UI_OWNERSHIP { UI_OWNERSHIP_TRANSFER = 0, UI_OWNERSHIP_COPY = 1 };

static const CLSID CLSID_PrismUIRibbonFramework = { 0x926749fa, 0x2615, 0x4987, { 0x88, 0x45, 0xc3, 0x3e, 0x65, 0xf2, 0xb9, 0x57 } };
static const CLSID CLSID_PrismUIRibbonImgFactory = { 0x0f7434b6, 0x59b6, 0x4250, { 0x99, 0x9e, 0xd1, 0x68, 0xd6, 0xae, 0x42, 0x93 } };
static const IID IID_PrismIUIFramework = { 0xf4f0385d, 0x6872, 0x43a8, { 0xad, 0x09, 0x4c, 0x33, 0x9c, 0xb3, 0xf5, 0xc5 } };
static const IID IID_PrismIUIApplication = { 0xd428903c, 0x729a, 0x491d, { 0x91, 0x0d, 0x68, 0x2a, 0x08, 0xff, 0x25, 0x22 } };
static const IID IID_PrismIUICommandHandler = { 0x75ae0a2d, 0xdc03, 0x4c9f, { 0x88, 0x83, 0x06, 0x96, 0x60, 0xd0, 0xbe, 0xb6 } };
static const IID IID_PrismIUIRibbon = { 0x803982ab, 0x370a, 0x4f7e, { 0xa9, 0xe7, 0x87, 0x84, 0x03, 0x6a, 0x6e, 0x26 } };
static const IID IID_PrismIUIImageFromBitmap = { 0x18aba7f3, 0x4c1c, 0x4ba2, { 0xbf, 0x6c, 0xf5, 0xc3, 0x32, 0x6f, 0xa8, 0x16 } };
static const IID IID_PrismIUIImage = { 0x23c8c838, 0x4de6, 0x436b, { 0xab, 0x01, 0x55, 0x54, 0xbb, 0x7c, 0x30, 0xdf } };

// UI_PKEY_SmallImage (pid 100) and UI_PKEY_LargeImage (pid 101)
static const PROPERTYKEY PKEY_SmallImage = { { 0x00000009, 0x7363, 0x696e, { 0x84, 0x41, 0x79, 0x8a, 0xcf, 0x5a, 0xeb, 0xb7 } }, 13 };
static const PROPERTYKEY PKEY_LargeImage = { { 0x00000007, 0x7363, 0x696e, { 0x84, 0x41, 0x79, 0x8a, 0xcf, 0x5a, 0xeb, 0xb7 } }, 13 };

static const PROPERTYKEY PKEY_FontProperties = { { 0x00000300, 0x7363, 0x696e, { 0x84, 0x41, 0x79, 0x8a, 0xcf, 0x5a, 0xeb, 0xb7 } }, 19 };
static const PROPERTYKEY PKEY_FontFamily     = { { 0x00000301, 0x7363, 0x696e, { 0x84, 0x41, 0x79, 0x8a, 0xcf, 0x5a, 0xeb, 0xb7 } }, 8 };
static const PROPERTYKEY PKEY_FontSize       = { { 0x00000302, 0x7363, 0x696e, { 0x84, 0x41, 0x79, 0x8a, 0xcf, 0x5a, 0xeb, 0xb7 } }, 5 };
static const PROPERTYKEY PKEY_FontBold       = { { 0x00000303, 0x7363, 0x696e, { 0x84, 0x41, 0x79, 0x8a, 0xcf, 0x5a, 0xeb, 0xb7 } }, 19 };
static const PROPERTYKEY PKEY_FontItalic     = { { 0x00000304, 0x7363, 0x696e, { 0x84, 0x41, 0x79, 0x8a, 0xcf, 0x5a, 0xeb, 0xb7 } }, 19 };
static const PROPERTYKEY PKEY_FontUnderline  = { { 0x00000305, 0x7363, 0x696e, { 0x84, 0x41, 0x79, 0x8a, 0xcf, 0x5a, 0xeb, 0xb7 } }, 19 };
static const PROPERTYKEY PKEY_FontStrike     = { { 0x00000306, 0x7363, 0x696e, { 0x84, 0x41, 0x79, 0x8a, 0xcf, 0x5a, 0xeb, 0xb7 } }, 19 };
static const PROPERTYKEY PKEY_FontFgColor    = { { 0x00000308, 0x7363, 0x696e, { 0x84, 0x41, 0x79, 0x8a, 0xcf, 0x5a, 0xeb, 0xb7 } }, 19 };

struct IPrismIUIImage : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetBitmap(HBITMAP* bitmap) = 0;
};

struct IPrismIUIImageFromBitmap : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreateImage(HBITMAP bitmap, UI_OWNERSHIP options, IPrismIUIImage** image) = 0;
};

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
    virtual HRESULT STDMETHODCALLTYPE SaveSettingsFromStream(IStream* pStream) = 0;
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

inline int MapCmdToWordPadBmpBase(UINT32 cmdId) {
    switch (cmdId) {
        case 101: return 60001; // New
        case 102: return 60009; // Open
        case 103: return 60017; // Save
        case 104: return 60161; // Save As
        case 106: return 60257; // Exit
        case 701: return 60249; // About
        case 201: return 51001; // Undo
        case 205: return 51006; // Redo
        case 204: return 60265; // Paste
        case 202: return 60285; // Cut
        case 203: return 60289; // Copy
        case 405: return 51011; // Decrease Indent
        case 406: return 51016; // Increase Indent
        case 404: return 51031; // Bullets
        case 407: return 60297; // Line Spacing
        case 401: return 51021; // Align Left
        case 402: return 60293; // Align Center
        case 403: return 51026; // Align Right
        case 408: return 60303; // Justify
        case 420: return 60308; // Picture
        case 421: return 60332; // Paint drawing
        case 422: return 60340; // Date and time
        case 423: return 60348; // Insert object
        case 430: return 60356; // Find
        case 431: return 60360; // Replace
        case 432: return 60365; // Select all
        case 650: return 60405; // Zoom in
        case 651: return 60413; // Zoom out
        case 652: return 60421; // Zoom 100%
    }
    return 0;
}

class NativeRibbonHost : public IPrismIUIApplication, public IPrismUICommandHandler {
public:
    HWND hwndParent = nullptr;
    HWND hwndRich = nullptr;
    IPrismIUIFramework* pFramework = nullptr;
    IPrismIUIImageFromBitmap* pImgFactory = nullptr;
    HMODULE hWordPadRes = nullptr;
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

    void ApplyFontStore(IPropertyStore* store) {
        if (!store || !hwndRich) return;
        CHARFORMAT2W cf{};
        cf.cbSize = sizeof(cf);
        PROPVARIANT pv;

        PropVariantInit(&pv);
        if (SUCCEEDED(store->GetValue(PKEY_FontFamily, &pv)) && pv.vt == VT_LPWSTR && pv.pwszVal && pv.pwszVal[0]) {
            cf.dwMask |= CFM_FACE;
            wcscpy_s(cf.szFaceName, pv.pwszVal);
        }
        PropVariantClear(&pv);

        PropVariantInit(&pv);
        if (SUCCEEDED(store->GetValue(PKEY_FontSize, &pv)) && pv.vt == VT_DECIMAL) {
            double sz = 0;
            if (SUCCEEDED(VarR8FromDec(&pv.decVal, &sz)) && sz > 0) {
                cf.dwMask |= CFM_SIZE;
                cf.yHeight = static_cast<LONG>(sz * 20.0);
            }
        }
        PropVariantClear(&pv);

        auto readTri = [&](REFPROPERTYKEY key, DWORD mask, DWORD eff) {
            PROPVARIANT v; PropVariantInit(&v);
            if (SUCCEEDED(store->GetValue(key, &v)) && v.vt == VT_UI4) {
                if (v.ulVal == 2) { cf.dwMask |= mask; cf.dwEffects |= eff; }
                else if (v.ulVal == 1) { cf.dwMask |= mask; cf.dwEffects &= ~eff; }
            }
            PropVariantClear(&v);
        };
        readTri(PKEY_FontBold, CFM_BOLD, CFE_BOLD);
        readTri(PKEY_FontItalic, CFM_ITALIC, CFE_ITALIC);
        readTri(PKEY_FontUnderline, CFM_UNDERLINE, CFE_UNDERLINE);
        readTri(PKEY_FontStrike, CFM_STRIKEOUT, CFE_STRIKEOUT);

        PropVariantInit(&pv);
        if (SUCCEEDED(store->GetValue(PKEY_FontFgColor, &pv)) && pv.vt == VT_UI4) {
            cf.dwMask |= CFM_COLOR;
            cf.crTextColor = static_cast<COLORREF>(pv.ulVal);
        }
        PropVariantClear(&pv);

        if (cf.dwMask != 0) {
            SendMessageW(hwndRich, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&cf));
            SetFocus(hwndRich);
        }
    }

    HRESULT STDMETHODCALLTYPE Execute(UINT32 commandId, UI_EXECUTIONVERB verb, const PROPERTYKEY* key, const PROPVARIANT* currentValue, void*) override {
        if (commandId == 310 && key && *key == PKEY_FontProperties && currentValue && currentValue->vt == VT_UNKNOWN && currentValue->punkVal) {
            if (verb == UI_EXECUTIONVERB_EXECUTE || verb == UI_EXECUTIONVERB_PREVIEW) {
                IPropertyStore* store = nullptr;
                if (SUCCEEDED(currentValue->punkVal->QueryInterface(IID_IPropertyStore, reinterpret_cast<void**>(&store))) && store) {
                    ApplyFontStore(store);
                    store->Release();
                }
            }
            return S_OK;
        }
        if (verb == UI_EXECUTIONVERB_EXECUTE && hwndParent) {
            PostMessageW(hwndParent, WM_COMMAND, MAKEWPARAM(commandId, 0), 0);
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE UpdateProperty(UINT32 commandId, REFPROPERTYKEY key, const PROPVARIANT*, PROPVARIANT* newValue) override {
        if (!newValue || !hWordPadRes || !pImgFactory) return E_NOTIMPL;
        bool isLarge = (key == PKEY_LargeImage);
        bool isSmall = (key == PKEY_SmallImage);
        if (!isLarge && !isSmall) return E_NOTIMPL;
        int baseId = MapCmdToWordPadBmpBase(commandId);
        if (baseId == 0) return E_NOTIMPL;
        // +0 = 16x16 small bitmap, +3 = 32x32 large bitmap inside wordpad.exe
        int resId = baseId + (isLarge ? 3 : 0);
        HBITMAP hbmp = static_cast<HBITMAP>(LoadImageW(hWordPadRes, MAKEINTRESOURCEW(resId), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION));
        if (!hbmp) return E_NOTIMPL;
        IPrismIUIImage* pImg = nullptr;
        if (SUCCEEDED(pImgFactory->CreateImage(hbmp, UI_OWNERSHIP_TRANSFER, &pImg)) && pImg) {
            PropVariantInit(newValue);
            newValue->vt = VT_UNKNOWN;
            newValue->punkVal = pImg;
            return S_OK;
        }
        DeleteObject(hbmp);
        return E_NOTIMPL;
    }

    bool TryInit(HWND hwnd, HWND rich, HINSTANCE hInst) {
        hwndParent = hwnd;
        hwndRich = rich;
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(CoCreateInstance(CLSID_PrismUIRibbonFramework, nullptr, CLSCTX_INPROC_SERVER,
            IID_PrismIUIFramework, reinterpret_cast<void**>(&pFramework))) || !pFramework) {
            return false;
        }
        CoCreateInstance(CLSID_PrismUIRibbonImgFactory, nullptr, CLSCTX_INPROC_SERVER,
            IID_PrismIUIImageFromBitmap, reinterpret_cast<void**>(&pImgFactory));
        hWordPadRes = LoadLibraryExW(L"C:\\\\Program Files\\\\Windows NT\\\\Accessories\\\\wordpad.exe", nullptr, LOAD_LIBRARY_AS_DATAFILE);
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
        pFramework->InvalidateUICommand(0, UI_INVALIDATIONS_ALLPROPERTIES, nullptr);
        return true;
    }

    void Shutdown() {
        if (pFramework) {
            pFramework->Destroy();
            pFramework->Release();
            pFramework = nullptr;
        }
        if (pImgFactory) {
            pImgFactory->Release();
            pImgFactory = nullptr;
        }
        if (hWordPadRes) {
            FreeLibrary(hWordPadRes);
            hWordPadRes = nullptr;
        }
        active = false;
        ribbonHeight = 0;
    }
};




