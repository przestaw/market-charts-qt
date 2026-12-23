#pragma once

#include "price_source.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>

namespace nbp {
inline constexpr int maxRateAgeDays = 7;
inline constexpr auto baseCurrency  = "PLN";
inline constexpr auto rateTable     = "A";

inline DailyPrices parse(const QByteArray& body, const QString& currency, QDate from, QDate to) {
  const auto doc  = QJsonDocument::fromJson(body);
  const bool gold = currency == baseCurrency;
  if (!gold && (doc["code"].toString() != currency || doc["table"].toString() != rateTable)) {
    return {};
  }
  const auto rows = gold ? doc.array() : doc["rates"].toArray();
  DailyPrices result;
  for (const auto& item : rows) {
    const auto row = item.toObject();
    const auto date =
        QDate::fromString(row[gold ? "data" : "effectiveDate"].toString(), Qt::ISODate);
    const double price = row[gold ? "cena" : "mid"].toDouble();
    if (!date.isValid() || date < from || date > to
        || (!result.isEmpty() && date <= result.lastKey()) || !std::isfinite(price) || price <= 0) {
      return {};
    }
    result.insert(date, price);
  }
  return result;
}

inline DailyPrices convert(const DailyPrices& gold, QDate from, double grams,
                           const DailyPrices* rates) {
  DailyPrices points;
  for (auto it = gold.lowerBound(from); it != gold.end(); ++it) {
    double price = it.value() * grams;
    if (rates) {
      auto rate = rates->upperBound(it.key());
      if (rate == rates->begin())
        return {};
      --rate;
      if (rate.key().daysTo(it.key()) > maxRateAgeDays)
        return {};
      price /= rate.value();
    }
    if (!std::isfinite(price) || price <= 0)
      return {};
    points.insert(it.key(), price);
  }
  return points;
}
} // namespace nbp
