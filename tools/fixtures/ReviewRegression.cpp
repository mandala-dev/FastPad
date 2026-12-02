#include "Scanner.h"
#include <windows.h>
#include <objbase.h>
#include <process.h>
#include <fstream>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;
int wmain(int argc, wchar_t** argv)
{
    if (argc != 2)
        return 2;
    auto engine = fs::absolute(argv[1]);
    GUID id{};
    if (FAILED(CoCreateGuid(&id)))
        return 1;
    wchar_t guid[40];
    StringFromGUID2(id, guid, 40);
    auto root = fs::temp_directory_path() / (std::wstring(L"FastPad review test ") + guid);
    fs::create_directory(root);
    auto previous = fs::current_path();
    int  result   = 1;
    try
    {
        fs::current_path(root);
        auto git = [](std::vector<const wchar_t*> args) {
            args.insert(args.begin(), L"git.exe");
            args.push_back(nullptr);
            if (_wspawnvp(_P_WAIT, L"git.exe", args.data()))
                throw std::runtime_error("Git fixture setup failed");
        };
        git({L"init", L"-q"});
        std::ofstream("original.cpp") << "int area(int width,int height) {\n if(width>37) return width*height;\n return width+1;\n}\n";
        git({L"add", L"original.cpp"});
        git({L"-c", L"user.name=Test", L"-c", L"user.email=test@example.invalid", L"commit", L"-qm", L"baseline"});
        std::ofstream("original.cpp", std::ios::app) << "// unrelated edit\n";
        SetFileAttributesW(L"original.cpp", FILE_ATTRIBUTE_READONLY);
        std::ofstream("new copy.cpp") << "int copied(int w,int h) { /* deliberate clone */\n if(w>37)return w*h; return w+1; }\n"
                                         "int different(int w,int h) { if(w>37)return w*w; return w+1; }\n"
                                         "int bug(){int *p=0;return *p;}\n"
                                         "int named(int w){constexpr int limit=99;if(w>limit)return w;return 0;}\n";
        std::atomic_bool stop{false};
        bool             inGit = false, nullPointer = false;
        int              clones = 0, numbers = 0, changed = 0;
        auto             summary = Scan(
            root, engine, stop, inGit, [&](Finding f) {
            if(f.kind==L"Possible duplicate") {
                if(f.first.name!=L"copied" || !f.first.changed || f.other.name!=L"area" || f.other.changed)
                    throw std::runtime_error("Incorrect duplicate pair");
                ++clones;
            }
            if(f.kind==L"Magic number"){++numbers;if(f.first.changed)++changed;}
            if(f.detail.starts_with(L"nullPointer")) nullPointer=true; }, [](auto) {});
        if (!inGit || summary != L"2 saved files reviewed" || clones != 1 || numbers != 3 || changed != 2 || !nullPointer)
            throw std::runtime_error("Unexpected workspace findings");
        std::cout << "Passed duplicate, near-match, magic-number, Cppcheck and Git filtering checks\n";
        result = 0;
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
    }
    fs::current_path(previous);
    for (const auto& item : fs::recursive_directory_iterator(root))
        if (item.is_regular_file())
            SetFileAttributesW(item.path().c_str(), FILE_ATTRIBUTE_NORMAL);
    fs::remove_all(root);
    return result;
}
