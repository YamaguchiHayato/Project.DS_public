#include "k2EngineLowPreCompile.h"
#include "VPDLoader.h"
#include <fstream>
#include <cctype>
#include <cstdlib>

using namespace nsK2EngineLow;

namespace
{
    const char* VPD_SIGNATURE = "Vocaloid Pose Data file"; // 先頭行
    const int SJIS_CODE_PAGE = 932;

    /// UTF-8 → ワイド文字
    std::wstring Utf8ToWide(const std::string& utf8)
    {
        if (utf8.empty()) return L"";
        int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), nullptr, 0);
        if (len <= 0) return L"";
        std::wstring wide(len, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), (int)utf8.size(), &wide[0], len);
        return wide;
    }

    /// 指定コードページ → UTF-8。変換できない並びがあれば false
    bool CodePageToUtf8(UINT codePage, const std::string& bytes, std::string& out)
    {
        out.clear();
        if (bytes.empty()) return true;
        const DWORD flags = (codePage == CP_UTF8) ? MB_ERR_INVALID_CHARS : 0;
        int wlen = MultiByteToWideChar(codePage, flags, bytes.c_str(), (int)bytes.size(), nullptr, 0);
        if (wlen <= 0) return false;
        std::wstring wide(wlen, L'\0');
        MultiByteToWideChar(codePage, flags, bytes.c_str(), (int)bytes.size(), &wide[0], wlen);
        int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), wlen, nullptr, 0, nullptr, nullptr);
        if (len <= 0) return false;
        out.resize(len);
        WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), wlen, &out[0], len, nullptr, nullptr);
        return true;
    }

    /// 行ごとに // 以降のコメントを外す
    std::string StripComments(const std::string& text)
    {
        std::string out;
        out.reserve(text.size());
        size_t pos = 0;
        while (pos < text.size()) {
            size_t end = text.find('\n', pos);
            if (end == std::string::npos) end = text.size();
            std::string line = text.substr(pos, end - pos);
            size_t comment = line.find("//");
            if (comment != std::string::npos) line.resize(comment);
            out += line;
            out += '\n';
            pos = end + 1;
        }
        return out;
    }

    /// 文字列から数値を順に取り出す
    std::vector<float> ReadNumbers(const std::string& body)
    {
        std::vector<float> values;
        const char* p = body.c_str();
        while (*p) {
            const char c = *p;
            const bool startsNumber = (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.';
            if (!startsNumber) { ++p; continue; }
            char* end = nullptr;
            float v = std::strtof(p, &end);
            if (end == p) { ++p; continue; }
            values.push_back(v);
            p = end;
        }
        return values;
    }

    std::string Trim(const std::string& s)
    {
        size_t b = 0, e = s.size();
        while (b < e && std::isspace((unsigned char)s[b])) ++b;
        while (e > b && std::isspace((unsigned char)s[e - 1])) --e;
        return s.substr(b, e - b);
    }
}

bool VPDLoader::Load(const std::string& utf8Path)
{
    m_bones.clear();
    m_morphs.clear();
    m_isLoaded = false;

    // 日本語のファイル名でも開けるよう、ワイド文字のパスで開く
    std::ifstream ifs(Utf8ToWide(utf8Path).c_str(), std::ios::binary);
    if (!ifs) {
        DebugPrintW(L"[VPDLoader] 開けませんでした: %hs\n", utf8Path.c_str());
        return false;
    }
    std::string bytes((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());

    // MMD は Shift-JIS で書く。UTF-8(BOM 付きを含む)で保存し直したものも読めるようにする
    std::string text;
    if (bytes.size() >= 3 && (unsigned char)bytes[0] == 0xEF && (unsigned char)bytes[1] == 0xBB && (unsigned char)bytes[2] == 0xBF) {
        text = bytes.substr(3);
    }
    else if (!CodePageToUtf8(SJIS_CODE_PAGE, bytes, text)) {
        text = bytes;
    }

    m_isLoaded = Parse(text);
    if (!m_isLoaded) {
        DebugPrintW(L"[VPDLoader] VPD として読めませんでした: %hs\n", utf8Path.c_str());
        m_bones.clear();
        m_morphs.clear();
    }
    return m_isLoaded;
}

bool VPDLoader::Parse(const std::string& utf8Text)
{
    if (utf8Text.compare(0, strlen(VPD_SIGNATURE), VPD_SIGNATURE) != 0) {
        return false;
    }
    const std::string text = StripComments(utf8Text);

    // "Bone0{名前\n ... }" と "Morph0{名前\n ... }" を順に拾う
    size_t pos = 0;
    while (true) {
        size_t brace = text.find('{', pos);
        if (brace == std::string::npos) break;

        // '{' の直前の語が Bone か Morph か
        size_t head = brace;
        while (head > 0 && std::isdigit((unsigned char)text[head - 1])) --head;
        const bool isBone = head >= 4 && text.compare(head - 4, 4, "Bone") == 0;
        const bool isMorph = head >= 5 && text.compare(head - 5, 5, "Morph") == 0;

        size_t lineEnd = text.find('\n', brace);
        size_t close = text.find('}', brace);
        if (lineEnd == std::string::npos || close == std::string::npos) break;
        if (close < lineEnd) lineEnd = close;

        const std::string name = Trim(text.substr(brace + 1, lineEnd - brace - 1));
        const std::vector<float> values = ReadNumbers(text.substr(lineEnd, close - lineEnd));
        pos = close + 1;

        if (isBone) {
            if (values.size() < 7) return false; // 移動3つ＋回転4つが要る
            VPDBonePose bone;
            bone.name = name;
            bone.position = { values[0], values[1], values[2] };
            bone.rotation = { values[3], values[4], values[5], values[6] };
            m_bones.push_back(bone);
        }
        else if (isMorph) {
            VPDMorphWeight morph;
            morph.name = name;
            morph.weight = values.empty() ? 0.0f : values[0];
            m_morphs.push_back(morph);
        }
    }
    return true;
}

const VPDBonePose* VPDLoader::FindBone(const std::string& utf8Name) const
{
    for (const auto& bone : m_bones) {
        if (bone.name == utf8Name) return &bone;
    }
    return nullptr;
}
