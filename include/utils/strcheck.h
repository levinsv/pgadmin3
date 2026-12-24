#pragma once

namespace Spoof
{
// настройки статистики текста, и коды настройки
constexpr uint32_t OPT_RU_EN_CONFUSABLE      = 1u << 1;// 'R' - смешаный текст. (отмечается каждая смена кодов, ru-en-ru  будет 2 и 3 символы)
constexpr uint32_t OPT_CONTROL_CHAR          = 1u << 2;// 'С' - проверять на символы 00 .. 31 (визуально не отмечаются)
constexpr uint32_t OPT_HOMOGLYPHS_CHAR       = 1u << 3;// 'H' - гомоглифы в словах или fullwidth-дубликаты ASCII
constexpr uint32_t OPT_INVISIBLE_CHAR        = 1u << 4;// 'I' - невидимые символы, смотри функцию IsInvisible (визуально не отмечаются)
constexpr uint32_t OPT_NBSP_CHAR             = 1u << 5;// 'N' - неразрывные/узкие пробелы
constexpr uint32_t OPT_PARA_LINE_SEP_CHAR    = 1u << 6;// 'P' - LINE_SEPARATOR, PARA_SERPARATOR (визуально не отмечаются)
constexpr uint32_t OPT_ALL_STAT_ENABLE       = 1u << 7;// 'S' - выводить итоговую статистику в контекстном окне, она считается не зависимо от прочих настроек.
//constexpr uint32_t OPT_DISABLE               = 1u << 8;
                                                       // '-' - не считать статистику. (отключить все опции)
                                                       // '+' - включить все опции статистики не зависимо от персональных настроек

enum colors
{
    Invisible=0,
    homoglyphs,
    nbsp,
    no_used
};
extern wxString darkColorBG[];
extern wxString lightColorBG[];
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
wxString getbgcolor(enum Spoof::colors n);
/**
 * @brief Читает настройки для маркеров или расширенного просмотра
 * 
 * @param nodename - узел настроек в json
 * @param coloropt - записывает 10 цветов, если они заданы или заполняет значением по умолчанию
 * В 0 храниться значение по умолчанию
 * @return возвращает битовый конфиг
 */
uint32_t ReadOptionsConfig(const wxString &nodename, std::unordered_map<uint32_t,wxString> &coloropt);
wxString checktoHtml(wxString &checktxt,bool testmode,int opt,int &errormask);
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

Result Scan(const wxString& text);
wxUChar AsciiFor(wxUChar c);
bool IsInvisible(wxUChar c);
//,const WordDict* ruDict = nullptr,const WordDict* enDict = nullptr
}
