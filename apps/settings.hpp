#pragma once

#include <QDate>
#include <QString>
#include <array>

struct Settings {
  QString source;
  QString instrument;
  QString range;
  QString currency;
  QString unit;
};

Settings parseSettings(const QByteArray& yaml);

struct Range {
  const char* name;
  QDate (*start)(QDate today, QDate first);
};

inline constexpr std::array ranges{
    Range{"1W", [](QDate d, QDate) { return d.addDays(-7); }},
    Range{"1M", [](QDate d, QDate) { return d.addMonths(-1); }},
    Range{"3M", [](QDate d, QDate) { return d.addMonths(-3); }},
    Range{"6M", [](QDate d, QDate) { return d.addMonths(-6); }},
    Range{"YTD", [](QDate d, QDate) { return QDate(d.year(), 1, 1); }},
    Range{"1Y", [](QDate d, QDate) { return d.addYears(-1); }},
    Range{"3Y", [](QDate d, QDate) { return d.addYears(-3); }},
    Range{"5Y", [](QDate d, QDate) { return d.addYears(-5); }},
    Range{"10Y", [](QDate d, QDate) { return d.addYears(-10); }},
    Range{"MAX", [](QDate, QDate first) { return first; }}};
