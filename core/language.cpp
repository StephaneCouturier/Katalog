/*LICENCE
    This file is part of Katalog

    Copyright (C) 2025, the Katalog Development team

    Author: Stephane Couturier (Symbioxy)

    Katalog is free software; you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation; either version 2 of the License, or
    (at your option) any later version.

    Katalog is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with Katalog; if not, write to the Free Software
    Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
*/
/*FILE DESCRIPTION
/////////////////////////////////////////////////////////////////////////////
// Application: Katalog
// File Name:   language.cpp
// Purpose:     Language management implementation
// Description: Centralizes language data and provides query interface
// Author:      Stephane Couturier
/////////////////////////////////////////////////////////////////////////////
*/

#include "language.h"
#include <QLocale>

// Static language data array - updated syntax for Language class
const QList<Language::LanguageData> Language::supportedLanguages = {
    {"bg_BG", "Bulgarian", ":/images/flags/bg.png"},
    {"cs_CZ", "Czech", ":/images/flags/cz.png"},
    {"da_DK", "Danish", ":/images/flags/dk.png"},
    {"de_DE", "German", ":/images/flags/de.png"},
    {"en_US", "English", ":/images/flags/us.png"},
    {"es_ES", "Spanish", ":/images/flags/es.png"},
    {"et_EE", "Estonian", ":/images/flags/ee.png"},
    {"fi_FI", "Finnish", ":/images/flags/fi.png"},
    {"fr_FR", "French", ":/images/flags/fr.png"},
    {"el_GR", "Greek", ":/images/flags/gr.png"},
    {"hi_IN", "Hindi", ":/images/flags/in.png"},
    {"hr_HR", "Croatian", ":/images/flags/hr.png"},
    {"hu_HU", "Hungarian", ":/images/flags/hu.png"},
    {"id_ID", "Indonesian", ":/images/flags/id.png"},
    {"it_IT", "Italian", ":/images/flags/it.png"},
    {"ja_JP", "Japanese", ":/images/flags/jp.png"},
    {"lt_LT", "Lithuanian", ":/images/flags/lt.png"},
    {"lv_LV", "Latvian", ":/images/flags/lv.png"},
    {"nb_NO", "Norwegian", ":/images/flags/no.png"},
    {"nl_NL", "Dutch", ":/images/flags/nl.png"},
    {"pl_PL", "Polish", ":/images/flags/pl.png"},
    {"pt_PT", "Portuguese", ":/images/flags/pt.png"},
    {"ro_RO", "Romanian", ":/images/flags/ro.png"},
    {"sl_SI", "Slovenian", ":/images/flags/si.png"},
    {"sk_SK", "Slovak", ":/images/flags/sk.png"},
    {"sr_RS", "Serbian", ":/images/flags/rs.png"},
    {"sv_SE", "Swedish", ":/images/flags/se.png"},
    {"uk_UA", "Ukrainian", ":/images/flags/ua.png"},
    {"zh_CN", "Chinese", ":/images/flags/cn.png"}
};

QStringList Language::getSupportedLanguages()
{
    QStringList codes;
    for (const auto& lang : supportedLanguages) {
        codes << lang.code;
    }
    return codes;
}

QIcon Language::getFlagIcon(const QString& languageCode)
{
    for (const auto& lang : supportedLanguages) {
        if (lang.code == languageCode) {
            return QIcon(lang.flagPath);
        }
    }
    return QIcon(":/images/flags/us.png"); // Default to US flag
}

QString Language::getDisplayName(const QString& languageCode)
{
    for (const auto& lang : supportedLanguages) {
        if (lang.code == languageCode) {
            return lang.displayName;
        }
    }
    return "English"; // Default
}

QString Language::getSystemLanguage()
{
    // The operating system's reading language first, then its region (LNG-F4).
    // QLocale::system().name() is the FORMAT/REGION locale, and on macOS and
    // Windows that is configured independently of the interface language, so on
    // its own it can name a language the user does not read. uiLanguages() is
    // the interface-language list, most preferred first.
    const QStringList supported = getSupportedLanguages();
    const QStringList uiLanguages = QLocale::system().uiLanguages();

    // Walk the list in the user's order of preference: a language lower in the
    // list never wins over a higher one Katalog supports (#831: "en-CA" then
    // French must give English, although Qt adds an exact "fr-FR" further down).
    for (const QString &tag : uiLanguages) {
        // Exact match, e.g. "en-US" -> "en_US".
        QString code = tag;
        code.replace(QLatin1Char('-'), QLatin1Char('_'));
        if (supported.contains(code))
            return code;

        // Then the language alone, e.g. "en-GB" -> the supported "en_US".
        // Resolved by code, never by list position (LNG-C1).
        const QString language = tag.section(QLatin1Char('-'), 0, 0).toLower();
        for (const QString &candidate : supported) {
            if (candidate.section(QLatin1Char('_'), 0, 0).compare(language, Qt::CaseInsensitive) == 0)
                return candidate;
        }
    }

    // Then the region locale, as before.
    const QString systemLocale = QLocale::system().name();
    if (supported.contains(systemLocale)) {
        return systemLocale;
    }
    return "en_US"; // Fallback
}

QString Language::getFlagPath(const QString& languageCode)
{
    for (const auto& lang : supportedLanguages) {
        if (lang.code == languageCode) {
            return lang.flagPath;
        }
    }
    return ":/images/flags/us.png"; // Default
}

bool Language::isLanguageSupported(const QString& languageCode)
{
    return getSupportedLanguages().contains(languageCode);
}
