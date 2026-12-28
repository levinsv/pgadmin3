#include "pgAdmin3.h"

#include <wx/textfile.h>
#include <wx/file.h>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "utils/strcheck.h"

namespace Spoof
{
wxString darkColorBG[] = {
"#9e0606",   // invisible
"#0655a0", // homoglyph
"#a50197"   // nbsp
};
wxString lightColorBG[] = {
"#ff7575ff",   // invisible
"#81c0fcff", // homoglyph
"#f189e9ff"   // nbsp
};
// проверять строки до этой длинны (ограничение размера)
int LimitCheckLength;
// Пара: латинская буква -> визуально похожая кириллическая.
// 0 в качестве значения не бывает: каждая запись возвращает двойника.
const std::unordered_map<wxUChar, wxUChar>& GetTable()
{
    static const std::unordered_map<wxUChar, wxUChar> table = {
        // Прописные латинские, совпадающие по начертанию с кириллицей
        {L'A', L'А'}, {L'B', L'В'}, {L'C', L'С'}, {L'E', L'Е'},
        {L'H', L'Н'}, {L'K', L'К'}, {L'M', L'М'}, {L'O', L'О'},
        {L'P', L'Р'}, {L'T', L'Т'}, {L'X', L'Х'}, {L'Y', L'У'},

        // Строчные латинские
        {L'a', L'а'}, {L'b', L'в'}, {L'c', L'с'}, {L'e', L'е'},
        {L'o', L'о'}, {L'p', L'р'}, {L'x', L'х'}, {L'y', L'у'},

        // Расширенная латиница: буквы соседних алфавитов,
        // начертательно близкие к кириллице
        {L'i', L'і'}, // i (U+0069)  -> і  (U+0456, укр.)
        {L's', L'ѕ'}, // s (U+0073)  -> ѕ  (U+0455, макед.)
        {L'j', L'ј'}, // j (U+006A)  -> ј  (U+0458, серб.)
        {L'S', L'Ѕ'}, // S (U+0053)  -> Ѕ  (U+0405)
        {L'J', L'Ј'}  // J (U+004A)  -> Ј  (U+0408)
    };
    return table;
}

// Возвращает кириллического двойника, если ch — латинская
// буква, визуально похожая на кириллицу. Иначе 0.
wxUChar GetCyrillicTwin(const wxUChar& ch)
{
    const auto& table = GetTable();
    auto it = table.find(ch);
    return it == table.end() ? wxUChar(0) : it->second;
}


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
        {0x00B7,'.'}, { 0x00AB, '\"' }, { 0x00BB, '\"' },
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
    //if (c == 0x00A0) return true;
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
//,const WordDict* ruDict, const WordDict* enDict
Result Scan(const wxString& text)
{
    Result r;
    const WordDict* ruDict = nullptr;
    const WordDict* enDict = nullptr;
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
bool isCyrillicChar(wxChar c) {
    return (( (c >= 0x0410 && c <= 0x042F) || c == 0x0401 || (c >= 0x0430 && c <= 0x044F) || c == 0x0451) );
}
bool isLatinChar(wxChar c) {
    return ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'));
}
wxString checktoHtml(wxString &checktxt,bool testmode,int opt,int &errormask) {
    wxString lstr;
    wxString fmt="<span style=\"background-color:%s\">%s</span>";
    wxString accum;
    errormask=0;
    enum Spoof::colors prev=Spoof::colors::no_used;
    // Вспомогательная лямбда для сброса накопленной группы в итоговую строку
    auto flush_accum = [&]() {
        if (testmode) return;
        if (!accum.IsEmpty()) {
            lstr += wxString::Format(fmt, Spoof::getbgcolor(prev), accum);
            accum.Clear();
            prev = Spoof::colors::no_used;
        }
    };
    bool is_ru_en=opt & OPT_RU_EN_CONFUSABLE;
    bool is_ctrl=opt & OPT_CONTROL_CHAR;
    bool is_nb= opt & OPT_NBSP_CHAR;
    bool is_hom=opt & OPT_HOMOGLYPHS_CHAR;
    bool is_para=opt & OPT_PARA_LINE_SEP_CHAR;
    bool is_inv=opt & OPT_INVISIBLE_CHAR;
    bool is_latin=false;
    int latin_char_count=0,ru_char_count=0;
    int sz=(int)checktxt.Length();
    wxChar g;
    wxChar c;
    auto it=checktxt.begin();
    int c_hom_ru = 0, c_hom_en = 0;
#define ADDSTR(x) if (!testmode) lstr+=(x)
    for(int i=0; i<sz; i++, ++it) {
        if (testmode && i>=LimitCheckLength) break;
        //c = checktxt[i];
        c = *it;
        if (is_hom || is_ru_en) {
            // будем проверять слова
            if (isLatinChar(c)) {
                latin_char_count++;
                if (testmode && c_hom_ru==0 && GetCyrillicTwin(c) != 0) c_hom_ru++;
                if (sz!=(i+1)) continue;  // Вся строка это одно слово и нужно обработать его
                i++;
            } else if (isCyrillicChar(c)) {
                ru_char_count++;
                if (testmode && c_hom_en==0 && AsciiFor(c) != 0) c_hom_en++;
                if (sz!=(i+1)) continue;
                i++;
            }
            // no word char
            int allchar=latin_char_count+ru_char_count;
            if (latin_char_count>ru_char_count) is_latin=true; else is_latin=false;
            if (testmode && latin_char_count && ru_char_count && (c_hom_en|| c_hom_ru||is_ru_en)) {
                if ((is_latin && c_hom_en)||(!is_latin && c_hom_ru)||is_ru_en ) {
                    errormask |= OPT_HOMOGLYPHS_CHAR;
                    is_hom = false;is_ru_en=false;
                }
            }
            if (!testmode && allchar>0) {
                flush_accum();
                prev = Spoof::colors::no_used;
                while (allchar>0) {
                    g=checktxt[i-allchar];
                    allchar--;
                    if (is_latin) {
                        // это строка с латинскими буквами значит отмечаем кириллицу
                        bool iss=false;
                        if ((is_ru_en && isCyrillicChar(g))) {errormask|=OPT_RU_EN_CONFUSABLE; iss=true;}
                        bool is_h=false;
                        if (is_hom && Spoof::AsciiFor(g) != 0) {errormask|=OPT_HOMOGLYPHS_CHAR; is_h=true;}
                        if (is_h || iss) {
                           if (prev != Spoof::colors::homoglyphs) {
                                flush_accum();
                                prev = Spoof::colors::homoglyphs;
                           }
                                accum << g;
                                continue;
                        }
                    } else {
                        // это строка с кириллицей значит отмечаем литиницу
                        bool iss=false;
                        if ((is_ru_en && isLatinChar(g))) {errormask|=OPT_RU_EN_CONFUSABLE; iss=true;}
                        bool is_h=false;
                        if (is_hom && GetCyrillicTwin(g) != 0) {errormask|=OPT_HOMOGLYPHS_CHAR; is_h=true;}
                        if (is_h || iss) {
                           if (prev != Spoof::colors::homoglyphs) {
                                flush_accum();
                                prev = Spoof::colors::homoglyphs;
                           }
                                accum << g;
                                continue;
                        }
                    }
                    flush_accum(); lstr += g;
                }
                flush_accum();
            }
            latin_char_count = 0; ru_char_count = 0; c_hom_ru = 0; c_hom_en = 0;
            if (sz==(i)) break;
        }
        // HTML-символы и пробелы всегда прерывают текущую группу
        if (c == '<') { flush_accum(); ADDSTR("&lt;"); continue; }
        if (c == '>') { flush_accum(); ADDSTR("&gt;"); continue; }
        if (c == '&') { flush_accum(); ADDSTR("&amp;"); continue; }
        if (c == ' ') { flush_accum(); ADDSTR("&nbsp;"); continue; }
        if (c < 0x20) {
                if (is_ctrl) errormask|=OPT_CONTROL_CHAR;
                if (c==0x08 || c=='\r') continue;
                flush_accum();
                if (c == '\n') { flush_accum(); ADDSTR("<br>");}
                        else { flush_accum(); ADDSTR(c); }
                continue;
        }
        if ((c == 0x2028 || c == 0x2029)&& is_para) { errormask|=OPT_PARA_LINE_SEP_CHAR;  flush_accum(); ADDSTR(c); continue;}
        // Определяем тип текущего символа
        enum Spoof::colors current_color = Spoof::colors::no_used;
        if ((c == 0x00A0 || c == 0x202F || c == 0x2007 || c == 0x2009) && is_nb) {
            current_color = Spoof::colors::nbsp;
            errormask|=OPT_NBSP_CHAR;
        } else if (Spoof::IsInvisible(c) && is_inv) {
            current_color = Spoof::colors::Invisible;
            errormask|=OPT_INVISIBLE_CHAR;
        } else if ((Spoof::AsciiFor(c)) != 0 && is_hom) {
                current_color = Spoof::colors::homoglyphs;
                errormask|=OPT_HOMOGLYPHS_CHAR;
        }
        if (testmode) continue;
        // Если символ требует форматирования
        if (current_color != Spoof::colors::no_used) {
            if (current_color == prev) {
                accum += c; // Тот же тип — просто добавляем в буфер
            } else {
                flush_accum(); // Разный тип — сначала записываем накопленное
                prev = current_color;
                accum += c;   // Начинаем новую группу
            }
        } else {
            // Обычный Unicode-символ сбрасывает группу
            flush_accum(); ADDSTR(c);
        }
    }
    // Сбрасываем остаток после окончания цикла
    flush_accum();
    if (testmode) {
        if (errormask) lstr="1";
    }
    return lstr;
#undef ADDSTR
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

wxString getbgcolor(enum Spoof::colors n) {
    return isDark() ? darkColorBG[n]: lightColorBG[n];
};
uint32_t ReadOptionsConfig(const wxString &nodename, std::unordered_map<uint32_t,wxString> &coloropt) {

    wxJSONValue opt(wxJSONType::wxJSONTYPE_OBJECT);
    wxJSONValue def(wxJSONType::wxJSONTYPE_OBJECT);
    wxString v;
    bool ischange=false;
	settings->ReloadJsonFileIfNeed();
    settings->ReadJsonObect(nodename, opt, def);
    LimitCheckLength = 16384;
    uint32_t conf=0;
    wxString defoptstr="rCHINPs";
    if (nodename=="PreviewOptions") defoptstr="rCHINPS";
auto setdef = [&](const wxString n, const wxString def)
{
        if (!opt.HasMember(n)) {
            if (def.IsEmpty()) return wxString("");
            opt[n]=def;
            ischange=true;
            return def;
        }
		if (opt[n].IsString()) {
			v=opt[n].AsString();
			if (v!="null") return opt[n].AsString();
		}
        return wxString("");
};

//    getTextParameter()
    if (!opt.IsNull()) {
        if (!opt.HasMember("limitCheckLength")) {
            LimitCheckLength = 16384;
            opt["limitCheckLength"]=LimitCheckLength;
            ischange=true;
        } else
            LimitCheckLength = opt["limitCheckLength"].AsInt();
        wxString defc=setdef("colorMarker","#ffa600");
        if (nodename=="PreviewOptions") ischange=false;
        wxString optcfg=setdef("checkConfig",defoptstr);
        coloropt.clear();
        // 9, 1-9 color = default color
        //for (int i=0;i<9;i++) coloropt.push_back(defc);
        // Parse config
        bool alldis=false;
        bool allen=false;
        wxString defcolor=defc;
        uint32_t lastopt=0;
        for(int i=0;i<(int)optcfg.Length();i++) {
            wxChar c=optcfg[i];
            wxString color;
            if (c=='-') {alldis=true;continue; }
            if (c=='+') {allen=true;continue; }
            if (c>='0' && c<='9') {
                // цвет маркера
                wxString fmt="colorMarker" + wxString(c);
                wxString cl=setdef(fmt,"");
                if (c=='0')
                            color="";
                        else
                            color= cl.IsEmpty() ? defcolor: cl;
                if (lastopt==0) defcolor=color;
                    else
                        coloropt[lastopt]=color;
            }
            uint32_t a=0;
            wxChar up= c>='a' && c<='z' ? c - 32 : c;
            bool dis=false;
            if (c!=up) dis=true;
            switch (up)
            {
                case 'R':
                    a = OPT_RU_EN_CONFUSABLE;    // 'R' - смешанный текст ru-en
                    break;
                case 'C':
                    a = OPT_CONTROL_CHAR;        // 'C' - управляющие символы 00..31
                    break;
                case 'H':
                    a = OPT_HOMOGLYPHS_CHAR;     // 'H' - гомоглифы / fullwidth ASCII
                    break;
                case 'I':
                    a = OPT_INVISIBLE_CHAR;      // 'I' - невидимые символы
                    break;
                case 'N':
                    a = OPT_NBSP_CHAR;           // 'N' - неразрывные/узкие пробелы
                    break;
                case 'P':
                    a = OPT_PARA_LINE_SEP_CHAR;  // 'P' - LINE/PARA SEPARATOR
                    break;
                case 'S':
                    a = OPT_ALL_STAT_ENABLE;     // 'S' - вывод итоговой статистики
                    break;
                default:
                    break;
            }
            lastopt=a;
            if (!allen && dis) a=0; // disable lower opt if no '+'
            if (a!=0 && !alldis) {
                coloropt[a]=defcolor;
                conf|=a;
            }
        }
        if (ischange) {
            settings->WriteJsonObect(nodename,opt);
        }
    }
    return conf;
}

} // namespace Spoof
