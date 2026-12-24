#include "pgAdmin3.h"
#include "utils/PreviewHtml.h"
#include "utils/json/jsonval.h"
#include "utils/csvfiles.h"
#include "log/Storage.h"
#include "utils/strcheck.h"

// Преобразует число из экспоненциальной записи ("1.234E-5") в обычную ("0.0001234").
// Если строка не содержит экспоненту или разобрать её не удалось,
// возвращается исходная строка без изменений.
wxString ExponentialToPlain(const wxString& input)
{
    wxString original=input;
    wxString s = input;
    s.Trim(false).Trim(true);
    if (s.empty())
        return original;

    const int ePos = s.Lower().Find('e');
    if (ePos == wxNOT_FOUND)
        return original;                        // экспоненты нет — оставляем как есть

    wxString mantissa = s.Left(ePos);    // часть до 'e'
    wxString expStr   = s.Mid(ePos + 1); // часть после 'e'
    expStr.Trim(false).Trim(true);

    // Знак мантиссы
    bool negative = false;
    if (!mantissa.empty() && (mantissa[0] == '+' || mantissa[0] == '-'))
    {
        negative = (mantissa[0] == '-');
        mantissa.Remove(0, 1);
    }

    // Целая и дробная части
    const int dotPos = mantissa.Find('.');
    wxString digits, frac;
    if (dotPos == wxNOT_FOUND)
        digits = mantissa;
    else
    {
        digits = mantissa.Left(dotPos);
        frac   = mantissa.Mid(dotPos + 1);
    }
    if (digits.empty())
        digits = "0";                    // поддержка записи вида ".5E2"

    // Проверяем, что это действительно цифры
    for (size_t i = 0; i < digits.length(); ++i)
        if (!wxIsdigit(digits[i])) return original;
    for (size_t i = 0; i < frac.length(); ++i)
        if (!wxIsdigit(frac[i]))  return original;

    // Экспонента
    long expVal = 0;
    if (!expStr.ToLong(&expVal))
        return original;

    // Все цифры подряд и позиция десятичного разделителя с учётом экспоненты
    const wxString all  = digits + frac;
    const long pointPos = (long)digits.length() + expVal;

    wxString result;
    if (pointPos <= 0)
        result = "0." + wxString('0', (size_t)(-pointPos)) + all;
    else if ((size_t)pointPos >= all.length())
        result = all + wxString('0', (size_t)pointPos - all.length());
    else
        result = all.Left(pointPos) + "." + all.Mid(pointPos);

    // Нормализация: ведущие нули целой части, хвостовые нули дробной
    const int rDot = result.Find('.');
    wxString intPart  = (rDot == wxNOT_FOUND) ? result : result.Left(rDot);
    wxString fracPart = (rDot == wxNOT_FOUND) ? wxString() : result.Mid(rDot + 1);

    size_t i = 0;
    while (i < intPart.length() && intPart[i] == '0') ++i;
    if (i == intPart.length())
        intPart = "0";
    else if (i > 0)
        intPart.Remove(0, i);

    while (!fracPart.empty() && fracPart.Last() == '0')
        fracPart.RemoveLast();

    result = fracPart.empty() ? intPart : intPart + "." + fracPart;
    if (negative && result != "0")
        result.Prepend('-');

    return result;
}

void PreviewHtml::InitColor() {
    wxJSONValue def(wxJSONType::wxJSONTYPE_OBJECT);
    def.SetType(wxJSONType::wxJSONTYPE_NULL);
    wxJSONValue opt(wxJSONType::wxJSONTYPE_OBJECT);
    opt.SetType(wxJSONType::wxJSONTYPE_NULL);
    extern sysSettings* settings;
    settings->ReadJsonObect("PreviewOptions", opt, def);

    //    settings->WriteJsonFile();
    if (!opt.IsNull()) {
        bgcolor = opt["bgcolor"].AsString();
        fgcolor = opt["fgcolor"].AsString();
        numcolor = opt["numcolor"].AsString();
        quotecolor = opt["quotecolor"].AsString();
    }
    else {
        wxColour frColor = settings->GetSQLBoxColourForeground();
        if (settings->GetSQLBoxUseSystemForeground())
        {
            frColor = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
        }
        fgcolor=frColor.GetAsString(wxC2S_HTML_SYNTAX);
        opt["fgcolor"] = fgcolor;
        bgcolor = "#FFFFE0";
        //4
        numcolor = settings->GetSQLBoxColour(4);
        wxColour cc(numcolor);
        if (cc.IsOk()) numcolor = cc.GetAsString(wxC2S_HTML_SYNTAX);
        //6
        quotecolor = settings->GetSQLBoxColour(6);
        wxColour ccc(quotecolor);
        if (ccc.IsOk()) quotecolor = ccc.GetAsString(wxC2S_HTML_SYNTAX);
       // wxFont fnt = settings->GetSQLFont();
      //  fname = fnt.GetFaceName();
      //  fsize = fnt.GetPointSize();
        //fnt.SetPointSize(fsize);

        opt["fgcolor"] = fgcolor;
        opt["bgcolor"] = bgcolor;
        opt["numcolor"] = numcolor;
        opt["quotecolor"] = quotecolor;
      //  opt["fontname"] = fname;
     //   opt["fontsize"]=fsize;
        settings->WriteJsonObect("PreviewOptions", opt);
    }
}
wxString PreviewHtml::Preview(const wxString& txt, fmtpreview type) {
    fmtpreview fmt = type;
    wxString fieldSep=",";
    wxString rowSep = "\n";
    bool iscsv = false;
    if (txt.StartsWith("automatic vacuum")&& fmt == fmtpreview::AUTO) fmt = fmtpreview::AUTOVACCUM;
    if (txt.StartsWith("automatic analyze") && fmt == fmtpreview::AUTO) fmt = fmtpreview::AUTOVACCUM;

//

    if (fmt == fmtpreview::AUTOVACCUM) {
        fieldSep = ",";
        rowSep = "\n";
    }
    else if (fmt == fmtpreview::CSV) {
        iscsv = true;
    }
    else if (fmt == fmtpreview::AUTO) {
        if (txt.Len()>MAX_TEXT_LEN_COLORIZE) {
            // simple format
            fmt = fmtpreview::SIMPLE_TEXT;
        }
    }
    // prepare csv
    std::vector<wxString> strlist;
    wxString tmpstr = txt;
    std::unordered_map<uint32_t,wxString> coloropt;
    opt=Spoof::ReadOptionsConfig(wxString("PreviewOptions"),coloropt);
    if (iscsv) {
        CSVTokenizer tk(txt);
        tmpstr = "";
        int nfield = 0;
        while (tk.HasMoreTokens()) {
            wxString field = tk.GetNextToken();

            if (!field.IsEmpty()) {
                if (!tmpstr.IsEmpty()) tmpstr += '\n'; // All not empty field as list rows
                tmpstr += field;
            }
            strlist.push_back(field);
            nfield++;
        }
        if (nfield == 26) {
            // log db csv format 14,15,16,17 version
            Line l=Storage::getLineParse(txt, true, "");
            strlist[15] = Storage::get_field(l, MyConst::colField::logHint); // bind value
            strlist[13] = Storage::get_field(l, MyConst::colField::logMessage); // bind value
        }

    }
    if (strlist.size() == 0) strlist.push_back(tmpstr);
    wxString html;
    for (size_t nf = 0; nf < strlist.size();nf++) {

        tmpstr = strlist[nf];
        int pos = 0;
        int len = tmpstr.Length();
        if (len == 0) continue;
        wxUniChar c;
        wxString currWord;
        wxString currDigits;
        wxString currSep;
        tokens.clear();
        bool quote = false;
        wxUniChar prevchar,quotechar;
        int startstr = -1;
        while (pos < len) {
            c = tmpstr[pos++];
            if (fmt == fmtpreview::SIMPLE_TEXT) {
                if (c=='&') html+="&amp;";
                else if (c=='<') html+="&lt;";
                else if (c=='>') html+="&gt;";
                //else if (c==' ') html+="&nbsp;";
                else if (c=='\n') html+="<br>";
                html+=c;
                continue;
            }
            if (!quote && (c=='"' || c=='\'')) quotechar = c;
            bool isquote = c == quotechar;
            if (quote) {
                if (prevchar == c && isquote) {
                    // repeat quote
                    prevchar = '\0';
                    continue;
                }
                if (prevchar == quotechar && !isquote) {
                    // end quote string
                    wxString tmp = tmpstr.Mid(startstr, pos - startstr - 1);
                    saveTokenIfNotEmpty(tmp, PREVIEW_QUOTE);
                    quote = false;
                    quotechar='\0';
                }
                else {
                    prevchar = c;
                    continue;
                }
            }
            if (quote == false && isquote) {
                saveTokenIfNotEmpty(currWord, PREVIEW_WORD);
                saveTokenIfNotEmpty(currDigits, PREVIEW_DIGITS);
                saveTokenIfNotEmpty(currSep, PREVIEW_SEP);
                quote = true;
                prevchar = '\0';
                startstr = pos - 1;
                continue;
            }
            if (fieldSep.Length() > 0 && fieldSep[0] == c) {
                //flag |= PREVIEW_ENDFIELD;
                saveTokenIfNotEmpty(currWord, PREVIEW_WORD);
                saveTokenIfNotEmpty(currDigits, PREVIEW_DIGITS);
                saveTokenIfNotEmpty(currSep, PREVIEW_SEP);
                currSep = c;
                saveTokenIfNotEmpty(currSep, PREVIEW_ENDFIELD);
                continue;
            }
            else if (rowSep.Length() > 0 && rowSep[0] == c) {
                //flag |= PREVIEW_ENDROW;
                saveTokenIfNotEmpty(currWord, PREVIEW_WORD);
                saveTokenIfNotEmpty(currDigits, PREVIEW_DIGITS);
                saveTokenIfNotEmpty(currSep, PREVIEW_SEP);
                currSep = c;
                saveTokenIfNotEmpty(currSep, PREVIEW_ENDROW);
                continue;
            }

            if ((c >= '0' && c <= '9') || (currDigits.Length() > 0 && c == '.')) {
                if (currWord.Length() == 0) { // diget not after word
                    saveTokenIfNotEmpty(currSep, PREVIEW_SEP);
                    currDigits += c;
                    continue;
                }
            }
            if (c == '-' || c == '+' || c == '.' || c == ',' ||
                c == ':' || c == '~' ||
                c == '@' || c == '*' || c == '/' ||
                c == '=' || c == '!' || c == '#' ||
                c == '&' || c == '%' || c == '^' ||
                c == '|' || c == '`' || c == '?' ||
                c == '>' || c == '<'
                || c == ';' || c == '_' || c == '(' || c == ')' || c == '[' || c == ']' || c == '{' || c == '}'
                || c == ' '
                )
            {
                saveTokenIfNotEmpty(currWord, PREVIEW_WORD);
                saveTokenIfNotEmpty(currDigits, PREVIEW_DIGITS);
                currSep += c;
                continue;
            }
            saveTokenIfNotEmpty(currSep, PREVIEW_SEP);
            if (currDigits.Length() > 0) {
                currWord = currDigits + currWord;
                currDigits = "";
            }
            currWord += c;
        }
        // last element
        if (quote) {
            wxString tmp = tmpstr.Mid(startstr);
            saveTokenIfNotEmpty(tmp, PREVIEW_QUOTE);
        }
        saveTokenIfNotEmpty(currWord, PREVIEW_WORD);
        saveTokenIfNotEmpty(currDigits, PREVIEW_DIGITS);
        saveTokenIfNotEmpty(currSep, PREVIEW_SEP);
        bool isfirst = true;
        if (fmt == fmtpreview::AUTO && txt.Len() < 256) {
            wxString normalnum = ExponentialToPlain(txt);
            wxString newtxt;
            if (normalnum.IsNumber()) {
                wxLongLong l = StrToLongLong(normalnum);
                if ((l > 999 || l < -999)) {
                    newtxt = "<hr>";
                    saveTokenIfNotEmpty(newtxt, PREVIEW_RAWHTML);
                    newtxt = NumToStrHuman(l);
                    saveTokenIfNotEmpty(newtxt, PREVIEW_WORD);
                    isfirst = false;
                }
            }
            if (normalnum != txt) {
                newtxt = "<br>";
                if (isfirst) {
                    newtxt = "<hr>";
                    saveTokenIfNotEmpty(newtxt, PREVIEW_RAWHTML);
                }
                else
                    saveTokenIfNotEmpty(newtxt, PREVIEW_RAWHTML);
                saveTokenIfNotEmpty(normalnum, PREVIEW_WORD);
            }
        }
        if (opt & Spoof::OPT_ALL_STAT_ENABLE && !iscsv) {
            Spoof::Result r = Spoof::Scan(txt);
            if (r.mixedEol || r.invisible || r.layoutWords.size()>0 || r.nbsp
                || r.lsPsep||r.crlf||r.lf||r.tabs||r.confusable) {
                wxString fmt;
                if (isfirst) {
                        fmt = "<hr>";
                        saveTokenIfNotEmpty(fmt, PREVIEW_RAWHTML);
                    }
                    auto flush = [&](wxString f,size_t value)
                        {
                            if (value!=0) {
                                fmt=wxString::Format(f,value);
                                saveTokenIfNotEmpty(fmt, PREVIEW_WORD|PREVIEW_ENDROW);
                            }
                        };
                flush("invisible chars: %zu",r.invisible);
                flush("nbsp: %zu",r.nbsp);
                flush("lsPsep: %zu",r.lsPsep);
                flush("crlf: %zu",r.crlf);
                flush("lf: %zu",r.lf);
                size_t p=r.layoutWords.size();
                flush("layoutWords: %zu",p);
                flush("tabs: %zu",r.tabs);
                flush("confusable: %zu",r.confusable);
                //flush("other: %zu",r.other);
            }
        }
        // Additonal styled
        wxString findstr = "";
        int p = 0;
        while (p >= 0) {
            int fp = FindElement(p, PREVIEW_ENDFIELD | PREVIEW_ENDROW, findstr, 1);
            if (fp > 0) {
                int pp = fp;
                while (pp > 0 && pp > p) {
                    pp--;
                    Element t2 = tokens[pp];
                    if (CHKFLAG2(t2.flags, PREVIEW_SEP) && t2.src.StartsWith(":")) {
                        // Right bound title
                        if (pp - p > 0) {
                            tokens[p].html = "<b>" + tokens[p].html;
                            tokens[pp - 1].html = tokens[pp - 1].html + "</b>";
                        }
                    }
                }
                fp++; // next field
                p = fp;
            }
            else break;
        }

        if (strlist.size() > 1) {
            // csv log
            wxString tit="field"+wxString::Format("%ld",nf+1);
            if (strlist.size() == 26) tit = titles_log[nf];
            tit = "<tr><td valign=\"top\"><b>" + tit + "</b></td>";
            html+=tit+"<td>" + generateHtml() + "</td></tr>";

        } else
            html+= generateHtml(); // tokens -> html
    }
    if (strlist.size() > 1) html = wxString::Format("<table BGCOLOR=\"%s\" CELLPADDING=\"1\">%s</table>",bgcolor,html);
    //wxString ttt = wxString::Format("<html><body BGCOLOR=\"%s\" TEXT=\"%s\">%s</body></html>", bgcolor, fgcolor, html);
    wxFont fntSQLBox = settings->GetSQLFont();
    wxString fontName = fntSQLBox.GetFaceName();
#ifdef __WXGTK__
    if (fontName.Find("Consolas")==-1) {
        fontName="Consolas,"+fontName;
    }
#endif
    if (strlist.size() > 1) html = wxString::Format("<table BGCOLOR=\"%s\" CELLPADDING=\"1\" style=\"font-family: %s;\">%s</table>",bgcolor,fontName,html);
    wxString ttt = html;
    return ttt;
}
bool PreviewHtml::saveTokenIfNotEmpty(wxString& savestr, int flag) {
        if (savestr.Length() > 0) {
            wxString tmp = savestr;
            if (CHKFLAG2(flag, PREVIEW_RAWHTML)) {
                // nothing
            } else {
                int err=0;
                tmp=Spoof::checktoHtml(tmp,false,opt,err);
            }
            if (CHKFLAG2(flag, PREVIEW_ENDROW)) tmp += "<br>";
            if (CHKFLAG2(flag, PREVIEW_DIGITS)) {
                int l = savestr.Length();
                if (l > 4 && !savestr.Contains('.')) {
                    int dl = 3;
                    wxString fmt;
                    std::vector<wxString> dd;
                    bool smalll = true;
                    while (l > 0) {
                        l = l - dl;
                        if (l < 0) {
                            dl = dl + l;
                            l = 0;
                        }
                        wxString d3 = savestr.Mid(l, dl);
                        if (smalll)
                            dd.push_back("<font size=+1>" + d3 + "</font>");
                        else 
                            dd.push_back(d3);
                        smalll = !smalll;
                    }
                    for (auto i = dd.rbegin(); i != dd.rend(); i++)
                     {
                        fmt += *i;
                    }
                    tmp = fmt;
               }
                wxString t = wxString::Format("<font color=\"%s\">%s</font>", numcolor, tmp);
                tmp = t;

            }
            if (CHKFLAG2(flag, PREVIEW_QUOTE)) {
                wxString t = wxString::Format("<font color=\"%s\">%s</font>",quotecolor,tmp);
                tmp = t;
            }
            tokens.push_back({savestr,tmp,flag});
            savestr = "";
            return true;
        }
        return false;

}
