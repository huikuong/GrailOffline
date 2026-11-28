#include "card_catalog.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <gdiplus.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <iostream>
#include <list>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace {

struct Entry {
    std::string kind;
    int modId;
    int engineKey;
    std::string title;
    std::string filename;
    int columns;
    int rows;
    int tile;
};

std::wstring fromUtf8(const std::string& input) {
    if (input.empty()) return {};
    const auto size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        input.data(), static_cast<int>(input.size()), nullptr, 0);
    if (!size) throw std::runtime_error("Invalid UTF-8 in card catalogue");
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
        input.data(), static_cast<int>(input.size()), &result[0], size);
    return result;
}

const std::vector<Entry>& loadEntries() {
    static const std::vector<Entry> entries = [] {
        const auto exe = executablePath();
        const auto indexPath = exe.substr(0, exe.find_last_of(L"/\\") + 1) + L"card-index.tsv";
        std::unique_ptr<FILE, decltype(&std::fclose)> file(_wfopen(indexPath.c_str(), L"rb"), &std::fclose);
        std::vector<Entry> result;
        if (!file) return result;
        std::array<char, 2048> buffer{};
        if (!std::fgets(buffer.data(), static_cast<int>(buffer.size()), file.get())) return result;
        while (std::fgets(buffer.data(), static_cast<int>(buffer.size()), file.get())) {
            std::array<std::string, 8> text;
            std::istringstream line(buffer.data());
            for (auto& field : text) {
                if (!std::getline(line, field, '\t')) throw std::runtime_error("Invalid card catalogue row");
            }
            result.push_back({text[0], std::stoi(text[1]), std::stoi(text[2]), text[3], text[4],
                std::stoi(text[5]), std::stoi(text[6]), std::stoi(text[7])});
        }
        return result;
    }();
    return entries;
}

std::wstring cardImagePath(const std::string& filename) {
    const auto exe = executablePath();
    const auto name = fromUtf8(filename);
    const auto bundled = exe.substr(0, exe.find_last_of(L"/\\") + 1) + L"simulator\\art\\catalog\\" + name;
    if (GetFileAttributesW(bundled.c_str()) != INVALID_FILE_ATTRIBUTES) return bundled;
    wchar_t documents[MAX_PATH]{};
    if (SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, SHGFP_TYPE_CURRENT, documents) != S_OK)
        throw std::runtime_error("Cannot locate Documents");
    return std::wstring(documents) + L"\\My Games\\Tabletop Simulator\\Mods\\Images\\" + name;
}

class GraphicsRuntime {
public:
    GraphicsRuntime() {
        Gdiplus::GdiplusStartupInput settings;
        if (Gdiplus::GdiplusStartup(&token, &settings, nullptr) != Gdiplus::Ok)
            throw std::runtime_error("Cannot initialize GDI+");
    }
    ~GraphicsRuntime() { Gdiplus::GdiplusShutdown(token); }
    GraphicsRuntime(const GraphicsRuntime&) = delete;
    GraphicsRuntime& operator=(const GraphicsRuntime&) = delete;
private:
    ULONG_PTR token{};
};

constexpr int categoryControl = 101;
constexpr int cardControl = 102;

struct Category {
    const char* kind;
    const wchar_t* label;
};
const std::array<Category, 4> categories{{
    {"hero", L"角色牌"},
    {"expansion", L"破晓角色牌"},
    {"special", L"角色专属牌"},
    {"basic", L"基础游戏牌"},
}};

const wchar_t* basicRules(int nameCode) {
    static const std::array<const wchar_t*, 12> rules{{
        L"",
        L"目标下回合行动前受到 1 点法术伤害。",
        L"目标下回合选择结束回合，或摸 3 张牌后继续行动。",
        L"为目标挡下一次可由圣盾抵挡的攻击或魔弹。",
        L"起始 2 点法术伤害，每转移一次增加 1 点。",
        L"应战时使用，可抵挡允许用圣光应对的攻击或魔弹。",
        L"风系攻击，基础命中伤害为 2。",
        L"水系攻击，基础命中伤害为 2。",
        L"火系攻击，基础命中伤害为 2。",
        L"地系攻击，基础命中伤害为 2。",
        L"雷系攻击，基础命中伤害为 2。",
        L"暗系攻击，基础命中伤害为 2，不能用攻击牌应战。",
    }};
    return nameCode > 0 && nameCode < static_cast<int>(rules.size()) ? rules[nameCode] : L"";
}

class GalleryWindow {
public:
    void create(HWND window) {
        category = CreateWindowW(L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP |
            CBS_DROPDOWNLIST | WS_VSCROLL, 0, 0, 0, 0, window,
            reinterpret_cast<HMENU>(categoryControl), nullptr, nullptr);
        cards = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"", WS_CHILD | WS_VISIBLE |
            WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, 0, 0, 0, 0, window,
            reinterpret_cast<HMENU>(cardControl), nullptr, nullptr);
        const auto font = reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT));
        SendMessageW(category, WM_SETFONT, font, TRUE);
        SendMessageW(cards, WM_SETFONT, font, TRUE);
        for (const auto& group : categories)
            SendMessageW(category, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(group.label));
        SendMessageW(category, CB_SETCURSEL, 0, 0);
        filter(window);
    }

    void filter(HWND window) {
        const auto current = SendMessageW(category, CB_GETCURSEL, 0, 0);
        visible.clear();
        SendMessageW(cards, LB_RESETCONTENT, 0, 0);
        if (current < 0 || static_cast<size_t>(current) >= categories.size()) return;
        for (const auto& entry : loadEntries()) {
            if (entry.kind != categories[current].kind) continue;
            visible.push_back(&entry);
            auto label = fromUtf8(entry.title);
            if (entry.kind == "basic") label += L"  ·  " + std::to_wstring(entry.modId);
            SendMessageW(cards, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        }
        SendMessageW(cards, LB_SETCURSEL, 0, 0);
        InvalidateRect(window, nullptr, TRUE);
    }

    void resize(int width, int height) {
        MoveWindow(category, 16, 16, leftWidth - 32, 200, TRUE);
        MoveWindow(cards, 16, 52, leftWidth - 32, std::max(1, height - 68), TRUE);
    }

    void paint(HDC dc, const RECT& bounds) {
        const int current = static_cast<int>(SendMessageW(cards, LB_GETCURSEL, 0, 0));
        if (current < 0 || static_cast<size_t>(current) >= visible.size()) return;
        const auto& entry = *visible[current];
        const auto title = fromUtf8(entry.title);
        const bool basic = entry.kind == "basic";
        RECT titleArea{leftWidth + 20, 14, bounds.right - 18, 41};
        SetBkMode(dc, TRANSPARENT);
        DrawTextW(dc, title.c_str(), -1, &titleArea, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);

        if (entry.filename != currentFile) {
            currentFile = entry.filename;
            const auto location = cardImagePath(currentFile);
            atlas.reset(Gdiplus::Image::FromFile(location.c_str(), FALSE));
        }
        if (!atlas || atlas->GetLastStatus() != Gdiplus::Ok || !atlas->GetWidth() ||
            !atlas->GetHeight() || entry.columns <= 0 || entry.rows <= 0) {
            RECT errorArea{leftWidth + 20, 60, bounds.right - 18, bounds.bottom - 18};
            DrawTextW(dc, L"找不到本机缓存的卡图。", -1, &errorArea, DT_CENTER | DT_TOP);
            return;
        }
        const auto tileWidth = static_cast<Gdiplus::REAL>(atlas->GetWidth()) / entry.columns;
        const auto tileHeight = static_cast<Gdiplus::REAL>(atlas->GetHeight()) / entry.rows;
        const int availableWidth = std::max(1L, bounds.right - leftWidth - 34);
        const int availableHeight = std::max(1L, bounds.bottom - (basic ? 104 : 66));
        const double ratio = std::min(static_cast<double>(availableWidth) / tileWidth,
                                      static_cast<double>(availableHeight) / tileHeight);
        const int width = static_cast<int>(tileWidth * ratio);
        const int height = static_cast<int>(tileHeight * ratio);
        const Gdiplus::RectF destination(static_cast<float>(leftWidth + 16 + (availableWidth - width) / 2),
            static_cast<float>(48 + (availableHeight - height) / 2), static_cast<float>(width), static_cast<float>(height));
        Gdiplus::Graphics graphics(dc);
        graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        graphics.DrawImage(atlas.get(), destination, (entry.tile % entry.columns) * tileWidth,
            (entry.tile / entry.columns) * tileHeight, tileWidth, tileHeight, Gdiplus::UnitPixel);
        if (basic) {
            RECT summary{leftWidth + 18, bounds.bottom - 48, bounds.right - 18, bounds.bottom - 8};
            DrawTextW(dc, basicRules(entry.engineKey), -1, &summary, DT_CENTER | DT_WORDBREAK | DT_NOPREFIX);
        }
    }

private:
    static constexpr int leftWidth = 214;
    HWND category = nullptr;
    HWND cards = nullptr;
    std::vector<const Entry*> visible;
    std::string currentFile;
    std::unique_ptr<Gdiplus::Image> atlas;
};

LRESULT CALLBACK handleWindow(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        return TRUE;
    }
    auto* gallery = reinterpret_cast<GalleryWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message) {
    case WM_CREATE:
        gallery->create(window);
        return 0;
    case WM_SIZE:
        gallery->resize(LOWORD(lParam), HIWORD(lParam));
        return 0;
    case WM_COMMAND:
        if (LOWORD(wParam) == categoryControl && HIWORD(wParam) == CBN_SELCHANGE)
            gallery->filter(window);
        if (LOWORD(wParam) == cardControl && HIWORD(wParam) == LBN_SELCHANGE)
            InvalidateRect(window, nullptr, TRUE);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        const auto dc = BeginPaint(window, &paint);
        RECT bounds{};
        GetClientRect(window, &bounds);
        gallery->paint(dc, bounds);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto* limits = reinterpret_cast<MINMAXINFO*>(lParam);
        limits->ptMinTrackSize = {560, 580};
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

} // namespace

std::wstring executablePath() {
    std::array<wchar_t, 32768> filename{};
    const DWORD length = GetModuleFileNameW(nullptr, filename.data(), static_cast<DWORD>(filename.size()));
    if (!length || length == filename.size()) throw std::runtime_error("Cannot find the executable folder");
    return std::wstring(filename.data(), length);
}

std::string roleTitle(int engineId) {
    if (engineId == 108) return "魔法少女（SP）";
    static const std::map<int, std::string> titles = [] {
        std::map<int, std::string> values;
        for (const auto& entry : loadEntries()) {
            if (entry.kind == "role_alias") values.emplace(entry.engineKey, entry.title);
        }
        return values;
    }();
    const auto found = titles.find(engineId);
    return found != titles.end() ? found->second : "角色 #" + std::to_string(engineId);
}

bool hasRoleCard(int engineId) {
    for (const auto& entry : loadEntries()) {
        if (entry.kind == "hero" && entry.engineKey == engineId) return true;
    }
    return false;
}

bool launchCardGallery() {
    const auto path = executablePath();
    std::wstring command = L"\"" + path + L"\" --cards";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(path.c_str(), &command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
            nullptr, nullptr, &startup, &process)) return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

int runCardGallery() {
    if (loadEntries().empty()) {
        MessageBoxW(nullptr, L"缺少 card-index.tsv。", L"星杯卡牌图鉴", MB_OK | MB_ICONERROR);
        return 1;
    }
    const GraphicsRuntime runtime;
    GalleryWindow gallery;
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW config{};
    config.lpfnWndProc = handleWindow;
    config.hInstance = instance;
    config.hCursor = LoadCursor(nullptr, IDC_ARROW);
    config.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    config.lpszClassName = L"GrailCardGallery";
    if (!RegisterClassW(&config)) return 1;
    const int height = std::min(870, GetSystemMetrics(SM_CYSCREEN) - 105);
    HWND window = CreateWindowW(config.lpszClassName, L"星杯卡牌图鉴", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 840, height, nullptr, nullptr, instance, &gallery);
    if (!window) return 1;
    ShowWindow(window, SW_SHOW);
    MSG event{};
    while (GetMessageW(&event, nullptr, 0, 0) > 0) {
        TranslateMessage(&event);
        DispatchMessageW(&event);
    }
    return 0;
}

int verifyCardGallery() {
    const GraphicsRuntime runtime;
    std::map<std::string, std::pair<unsigned, unsigned>> sizes;
    std::map<std::string, int> counts;
    for (const auto& card : loadEntries()) {
        if (card.kind == "role_alias") continue;
        auto found = sizes.find(card.filename);
        if (found == sizes.end()) {
            const auto path = cardImagePath(card.filename);
            Gdiplus::Image atlas(path.c_str());
            if (!atlas.GetWidth() || !atlas.GetHeight())
                throw std::runtime_error("Cannot open card atlas: " + card.filename);
            found = sizes.emplace(card.filename, std::make_pair(atlas.GetWidth(), atlas.GetHeight())).first;
        }
        if (card.columns <= 0 || card.rows <= 0 || card.tile < 0 ||
            card.tile >= card.columns * card.rows ||
            found->second.first < static_cast<unsigned>(card.columns) ||
            found->second.second < static_cast<unsigned>(card.rows))
            throw std::runtime_error("Invalid atlas tile for card " + std::to_string(card.modId));
        ++counts[card.kind];
    }
    if (counts != std::map<std::string, int>{{"basic", 150}, {"hero", 72}, {"special", 24}, {"expansion", 12}})
        throw std::runtime_error("Unexpected card counts");
    for (const auto& item : counts) std::cout << item.first << '=' << item.second << ' ';
    std::cout << "atlases=" << sizes.size() << '\n';
    return 0;
}
