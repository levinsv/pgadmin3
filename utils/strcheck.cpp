#include "pgAdmin3.h"
#include <wx/string.h>
#include <wx/textfile.h>
#include <wx/file.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Spoof
{

// ============================ РЕЗУЛЬТАТ ============================
struct Result
{
    size_t invisible  = 0; // невидимые и служебные символы
    size_t confusable = 0; // гомоглифы в словах со смешанным алфавитом
    size_t likely     = 0; // слова целиком из гомоглифов
    size_t other      = 0; // прочий не-ASCII (кириллица, «», эмодзи...)

    size_t crlf     = 0;   // Windows: \r\n
    size_t lf       = 0;   // Unix: \n
    size_t cr       = 0;   // старый Mac: \r
    size_t lsPsep   = 0;   // U+2028 / U+2029
    size_t nbsp     = 0;   // неразрывные/узкие пробелы
    size_t tabs     = 0;   // \t
    size_t otherCtrl= 0;   // прочие управляющие ASCII
    bool   mixedEol = false;

    size_t layoutSwaps = 0;                // слов с неверной раскладкой
    std::vector<wxString> layoutWords;     // их переводы (или оригиналы)
    std::vector<wxString> suspiciousWords; // слова с гомоглифами
};

// ======================= ТАБЛИЦА ГОМОГЛИФОВ ========================
const std::unordered_map<wxUChar, wxUChar>& Homoglyphs()
{
    static const std::unordered_map<wxUChar, wxUChar> m = {
        // кириллица строчные
        {0x0430,'a'},{0x0435,'e'},{0x043E,'o'},{0x0440,'p'},{0x0441,'c'},{0x0443,'y'},
        {0x0445,'x'},{0x043A,'k'},{0x043C,'m'},{0x043D,'n'},{0x0442,'t'},{0x0432,'B'},
        {0x0456,'i'},{0x0455,'s'},{0x0458,'j'},{0x04BB,'h'},{0x0501,'d'},{0x050B,'q'},
        {0x050D,'w'},
        // кириллица прописные
        {0x0410,'A'},{0x0412,'B'},{0x0415,'E'},{0x041A,'K'},{0x041C,'M'},{0x041D,'H'},
        {0x041E,'O'},{0x0420,'P'},{0x0421,'C'},{0x0422,'T'},{0x0423,'Y'},{0x0425,'X'},
        {0x0406,'I'},{0x0408,'J'},{0x050C,'W'},
        // греческий
        {0x03B1,'a'},{0x03BF,'o'},{0x03C5,'u'},{0x03BD,'v'},{0x03B9,'i'},{0x03BA,'k'},
        {0x03C1,'p'},{0x03C4,'t'},{0x03C7,'x'},{0x03B5,'e'},{0x03B7,'n'},{0x03C9,'w'},
        {0x03C3,'s'},
        {0x0391,'A'},{0x0392,'B'},{0x0395,'E'},{0x0396,'Z'},{0x0397,'H'},{0x0399,'I'},
        {0x039A,'K'},{0x039C,'M'},{0x039D,'N'},{0x039F,'O'},{0x03A1,'P'},{0x03A4,'T'},
        {0x03A5,'Y'},{0x03A7,'X'},
        // псевдодефисы и псевдокавычки
        {0x2010,'-'},{0x2011,'-'},{0x2012,'-'},{0x2013,'-'},{0x2014,'-'},{0x2015,'-'},
        {0x2212,'-'},
        {0x2018,'\''},{0x2019,'\''},{0x201A,','},{0x201C,'\"'},{0x201D,'\"'},
        {0x201E,'\"'},{0x2032,'\''},{0x2033,'\"'},{0x00B4,'\''},{0x02BC,'\''},
        {0x00B7,'.'},
        // над- и подстрочные цифры
        {0x00B9,'1'},{0x00B2,'2'},{0x00B3,'3'},{0x2070,'0'},
        {0x2074,'4'},{0x2075,'5'},{0x2076,'6'},{0x2077,'7'},{0x2078,'8'},{0x2079,'9'},
        {0x2080,'0'},{0x2081,'1'},{0x2082,'2'},{0x2083,'3'},{0x2084,'4'},
        {0x2085,'5'},{0x2086,'6'},{0x2087,'7'},{0x2088,'8'},{0x2089,'9'},
        // римские цифры одним символом
        {0x2160,'I'},{0x2164,'V'},{0x2169,'X'},{0x216C,'L'},{0x216D,'C'},
        {0x216E,'D'},{0x216F,'M'},
        {0x2170,'i'},{0x2174,'v'},{0x2179,'x'},{0x217C,'l'},{0x217D,'c'},
        {0x217E,'d'},{0x217F,'m'},
        {0x2113,'l'}
    };
    return m;
}

wxUChar AsciiFor(wxUChar c)
{
    const auto& m = Homoglyphs();
    const auto it = m.find(c);
    if (it != m.end())
        return it->second;
    if (c >= 0xFF01 && c <= 0xFF5E)   // fullwidth-дубликаты ASCII
        return c - 0xFEE0;
    return 0;
}

bool IsInvisible(wxUChar c)
{
    if (c == 0x00A0) return true;
    if (c == 0x00AD) return true;
    if (c >= 0x0300 && c <= 0x036F) return true;
    if (c == 0x061C || c == 0x180E) return true;
    if (c >= 0x2000 && c <= 0x200F) return true;
    if (c >= 0x202A && c <= 0x202E) return true;
    if (c == 0x202F || c == 0x205F || c == 0x3000) return true;
    if (c >= 0x2060 && c <= 0x2064) return true;
    if (c >= 0x2066 && c <= 0x2069) return true;
    if (c == 0xFEFF) return true;
    return false;
}

// ============================ СЛОВАРЬ ==============================
class WordDict
{
public:
    bool Load(const wxString& path)
    {
        if (!wxFileExists(path))
            return false;

        wxTextFile f;
        if (!f.Open(path))
            return false;

        for (size_t i = 0; i < f.GetLineCount(); ++i)
        {
            wxString w = Normalize(f.GetLine(i).Trim(false).Trim(true));
            if (!w.empty())
                m_words.insert(w);
        }
        return !m_words.empty();
    }

    bool Loaded()  const { return !m_words.empty(); }
    bool Contains(const wxString& word) const
    {
        return m_words.count(Normalize(word)) != 0;
    }

private:
    static wxString Normalize(const wxString& s)
    {
        wxString w = s.Lower();
        w.Replace("\xD1\x91", "\xD0\xB5"); // ё -> е
        w.Replace("\xD0\x81", "\xD0\xB5"); // Ё -> Е
        return w;
    }
    std::unordered_set<wxString> m_words;
};

// ======================== ТАБЛИЦЫ РАСКЛАДКИ ========================
const std::unordered_map<wxUChar, wxUChar>& QwertyToRu()
{
    static const std::unordered_map<wxUChar, wxUChar> m = {
        {'q',0x0439},{'w',0x0446},{'e',0x0443},{'r',0x043A},{'t',0x0435},{'y',0x043D},
        {'u',0x0433},{'i',0x0448},{'o',0x0449},{'p',0x0437},{'[',0x0445},{']',0x044A},
        {'a',0x0444},{'s',0x044B},{'d',0x0432},{'f',0x0430},{'g',0x043F},{'h',0x0440},
        {'j',0x043E},{'k',0x043B},{'l',0x0434},{';',0x0436},{'\'',0x044D},
        {'z',0x044F},{'x',0x0447},{'c',0x0441},{'v',0x043C},{'b',0x0438},{'n',0x0442},
        {'m',0x044C},{',',0x0431},{'.',0x044E},{'`',0x0451},
        {'Q',0x0419},{'W',0x0426},{'E',0x0423},{'R',0x041A},{'T',0x0415},{'Y',0x041D},
        {'U',0x0413},{'I',0x0428},{'O',0x0429},{'P',0x0417},{'{',0x0425},{'}',0x042A},
        {'A',0x0424},{'S',0x042B},{'D',0x0412},{'F',0x0410},{'G',0x041F},{'H',0x0420},
        {'J',0x041E},{'K',0x041B},{'L',0x0414},{':',0x0416},{'"',0x042D},
        {'Z',0x042F},{'X',0x0427},{'C',0x0421},{'V',0x041C},{'B',0x0418},{'N',0x0422},
        {'M',0x042C},{'<',0x0411},{'>',0x042E},{'~',0x0401}
    };
    return m;
}

const std::unordered_map<wxUChar, wxUChar>& RuToQwerty()
{
    static const std::unordered_map<wxUChar, wxUChar> m = []()
    {
        std::unordered_map<wxUChar, wxUChar> r;
        for (const auto& p : QwertyToRu())
            r[p.second] = p.first;
        return r;
    }();
    return m;
}

wxString Decode(const wxString& w, const std::unordered_map<wxUChar, wxUChar>& table)
{
    wxString r;
    for (size_t i = 0; i < w.length(); ++i)
    {
        const auto it = table.find(w[i]);
        if (it == table.end())
            return wxString();
        r << wxChar(it->second);
    }
    return r;
}

// ==================== БИГРАММНАЯ ЭВРИСТИКА =========================
const std::unordered_set<wxString>& RuBigrams()
{
    static const std::unordered_set<wxString> s = {
        "ст","но","то","на","ен","ов","ни","ра","во","ко","ва","ро","та","не","по",
        "он","ли","ед","го","ол","ел","ре","ин","ем","мо","тс","ер","ла","се","ло",
        "ом","ых","со","ми","ть","ду","ле","ск","ос","ка","ес","ой","хо","ят","ах",
        "чт","ам","ет","ль","ви","де","уж","ну","бл","из","ан","от","ки","ые","мм",
        // частые биграммы, которых не хватало
        "за","ма","ти","ил","це","ся","ал","ие","ны","ий","ог","ве","бы","ды",
        "ей","пр","ое","ая","ич","жд","нь","вы","ив","ди","ад","ку","шк","ик",
        "ат","еч","ич"
    };
    return s;
}

const std::unordered_set<wxString>& EnBigrams()
{
    static const std::unordered_set<wxString> s = {
        "th","he","in","er","an","re","on","at","en","nd","ti","es","or","te","of",
        "ed","is","it","al","ar","st","to","nt","ng","se","ha","as","ou","io","le",
        "ve","co","me","de","hi","ri","ro","ic","ne","ea","ra","ce","li","ch","ll",
        "be","ma","si","om","ur","ca","el","ta","ns","di","fo","ho","pe","ec","pr",
        // частые сочетания согласных и гласных
        "am","un","ct","ff","tt","pp","ss","ck","ry","ot","ut","ul","tr","pl","bl",
        "gr","fr","dr","br","cl","fl","gl","sl","sp","sm","sn","sw","tw","wh","wr",
        "kn","gh","ph","sh","ai","ee","oo","ie","ay","oy","ld","lk","mp","nk",
        "rd","rk","rm","rn","rt","rs"
    };
    return s;
}

static double Coverage(const wxString& w, const std::unordered_set<wxString>& table)
{
    if (w.length() < 2)
        return 0.0;
    size_t hit = 0;
    for (size_t i = 0; i + 1 < w.length(); ++i)
        if (table.count(w.Mid(i, 2)))
            ++hit;
    return double(hit) / double(w.length() - 1);
}

// Уверенное срабатывание: русская интерпретация читаема, английская — нет
static bool LooksLikeSwapStrong(const wxString& ascii, const wxString& cyr)
{
    return !cyr.empty()
        && Coverage(cyr, RuBigrams())  >= 0.60
        && Coverage(ascii, EnBigrams()) <= 0.30;
}

static bool LooksLikeSwapStrongEn(const wxString& cyr, const wxString& ascii)
{
    return !ascii.empty()
        && Coverage(ascii, EnBigrams()) >= 0.60
        && Coverage(cyr, RuBigrams())   <= 0.30;
}

// ============================ SCAN =================================
inline Result Scan(const wxString& text,
                   const WordDict* ruDict = nullptr,
                   const WordDict* enDict = nullptr)
{
    Result r;

    // единая итерация по кодовым точкам на всех платформах
    const std::wstring wstr = text.ToStdWstring();

    auto isWordChar = [](wxUChar c)
    {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
               (c >= '0' && c <= '9') || c == '_' || AsciiFor(c) != 0;
    };

    std::vector<wxUChar> word;
    auto flush = [&]()
    {
        if (word.empty())
            return;

        wxString original, mapped;
        size_t nAscii = 0, nHom = 0;
        bool allAscii = true, allRu = true;
        for (wxUChar c : word)
        {
            original << wxChar(c);
            if (c < 0x80) { mapped << wxChar(c); ++nAscii; allRu = false; }
            else
            {
                const wxUChar a = AsciiFor(c);
                mapped << (a ? wxChar(a) : wxChar('?'));
                ++nHom;
                allAscii = false;
                if (RuToQwerty().count(c) == 0)
                    allRu = false;
            }
        }

        // ---- детекция неверной раскладки (словарь + биграммы) ----
        if (word.size() >= 4 && allAscii)
        {
            const wxString ru = Decode(original, QwertyToRu());
            bool swap = false;
            if (ruDict && ruDict->Loaded())
            {
                if (ruDict->Contains(ru))
                    swap = true;                    // точное словарное совпадение
                else
                    swap = LooksLikeSwapStrong(original, ru); // только уверенные
            }
            else
                swap = LooksLikeSwapStrong(original, ru);     // словаря нет

            if (swap)
            {
                ++r.layoutSwaps;
                r.layoutWords.push_back(ru);
                word.clear();
                return;
            }
        }
        else if (word.size() >= 4 && allRu)
        {
            const wxString en = Decode(original, RuToQwerty());
            bool swap = false;
            if (enDict && enDict->Loaded())
            {
                if (enDict->Contains(en))
                    swap = true;
                else
                    swap = LooksLikeSwapStrongEn(original, en);
            }
            else
                swap = LooksLikeSwapStrongEn(original, en);

            if (swap)
            {
                ++r.layoutSwaps;
                r.layoutWords.push_back(en);
                word.clear();
                return;
            }
        }

        // ---- гомоглифы ----
        const bool hasDigit = mapped.find_first_of("0123456789") != wxString::npos;

        if (nAscii && nHom)          // смешанный алфавит — почти наверняка подделка
        {
            r.confusable += nHom;
            r.suspiciousWords.push_back(original);
        }
        else if (nHom && !nAscii &&
                 (word.size() >= 4 || (word.size() >= 2 && hasDigit)))
        {
            r.likely += nHom;
            r.suspiciousWords.push_back(original);
        }
        word.clear();
    };

    for (size_t k = 0; k < wstr.size(); ++k)
    {
        wxUChar c = (wxUChar)wstr[k];

        // ---- переводы строк: пары первыми ----
        if (c == '\r')
        {
            flush();
            if (k + 1 < wstr.size() && wstr[k + 1] == L'\n') { ++r.crlf; ++k; }
            else                                               ++r.cr;
            continue;
        }
        if (c == '\n')        { flush(); ++r.lf; continue; }
        if (c == 0x2028 || c == 0x2029) { flush(); ++r.lsPsep; continue; }

        if (c == '\t')        { flush(); ++r.tabs; continue; }
        if (c == 0x00A0 || c == 0x202F || c == 0x2007 || c == 0x2009)
                              { flush(); ++r.nbsp; continue; }

        if (c < 0x20 || c == 0x7F)  { flush(); ++r.otherCtrl; continue; }
        if (c == ' ')               { flush(); continue; }
        if (IsInvisible(c))         { flush(); ++r.invisible; continue; }
        if (isWordChar(c))          { word.push_back(c); continue; }

        // ASCII-пунктуация — чисто; other теперь только не-ASCII
        if (c < 0x80)               { flush(); continue; }
        flush(); ++r.other;
    }
    flush();

    int eolKinds = 0;
    if (r.crlf)   ++eolKinds;
    if (r.lf)     ++eolKinds;
    if (r.cr)     ++eolKinds;
    if (r.lsPsep) ++eolKinds;
    r.mixedEol = eolKinds > 1;

    return r;
}

// ========================= ОЧИСТКА =================================
enum EolMode { KeepEol, ToLf, ToCrlf };

inline wxString ToAsciiSafe(const wxString& text, EolMode eol = ToLf)
{
    const std::wstring wstr = text.ToStdWstring();
    wxString out;

    for (size_t i = 0; i < wstr.size(); ++i)
    {
        wxUChar u = (wxUChar)wstr[i];

        if (u == '\r')
        {
            if (i + 1 < wstr.size() && wstr[i + 1] == L'\n') ++i;
            if (eol == ToCrlf) out << "\r\n";
            else if (eol == ToLf) out << '\n';
            continue; // KeepEol: \r\n уже разобран, одиночный \r отбрасываем
        }
        if (u == '\n')
        {
            if (eol == ToCrlf) out << "\r\n";
            else               out << '\n';
            continue;
        }
        if (u == 0x2028 || u == 0x2029)
        {
            if (eol == ToCrlf) out << "\r\n";
            else               out << '\n';
            continue;
        }

        if (u < 0x80)        { out << wxChar(u); continue; }
        if (IsInvisible(u))  { continue; }
        const wxUChar a = AsciiFor(u);
        out << (a ? wxChar(a) : wxChar('?'));
    }
    return out;
}

} // namespace Spoof
