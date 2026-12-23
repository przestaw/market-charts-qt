#include "nbp_prices.hpp"
#include "price_source.hpp"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <algorithm>
#include <array>
#include <stdexcept>

namespace {

constexpr auto sourceId         = "nbp";
constexpr auto instrumentId     = "gold";
constexpr auto title            = "Złoto NBP";
constexpr auto attribution      = "Narodowy Bank Polski";
constexpr auto endpoint         = "https://api.nbp.pl/api/%1/%2/%3/?format=json";
constexpr auto goldPath         = "cenyzlota";
constexpr auto ratesPath        = "exchangerates/rates/%1/%2";
constexpr int timeoutMs         = 15'000;
constexpr int requestIntervalMs = 1'000;
constexpr int maxRequestDays    = 93;
const QDate firstGoldDate(2013, 1, 2);
constexpr double gramsPerTroyOunce = 31.1034768;
constexpr std::array currenciesAvailable{nbp::baseCurrency, "EUR", "USD"};
struct Weight {
  const char* name;
  double grams;
};
constexpr std::array weights{Weight{"1 g", 1}, Weight{"10 g", 10}, Weight{"100 g", 100},
                             Weight{"1 oz", gramsPerTroyOunce}};

struct History {
  DailyPrices prices;
  QDate from;
};

class NbpGold final : public PriceSource {
public:
  explicit NbpGold(QNetworkAccessManager& manager) : network(manager) {
    spacing.setSingleShot(true);
    spacing.setTimerType(Qt::PreciseTimer);
    connect(&spacing, &QTimer::timeout, this, &NbpGold::update);
  }

  ~NbpGold() override { cancel(); }

  QDate firstDate() const override { return firstGoldDate; }

  QStringList currencies() const override {
    return {currenciesAvailable.begin(), currenciesAvailable.end()};
  }

  QStringList units() const override {
    QStringList result;
    for (const auto& weight : weights)
      result.append(weight.name);
    return result;
  }

  void load(const PriceRequest& selection, bool refresh) override {
    pending = false;
    const auto weight =
        std::ranges::find_if(weights, [&](const Weight& w) { return selection.unit == w.name; });
    if (weight == weights.end() || !currencies().contains(selection.currency)
        || !selection.from.isValid() || selection.from < firstGoldDate
        || selection.to < selection.from) {
      cancel();
      emit failed("NBP: nieprawidłowy zakres, waluta lub jednostka.");
      return;
    }
    if (refresh || selection.to != request.to) {
      cancel();
      history.clear();
    }
    request = selection;
    grams   = weight->grams;
    pending = true;
    update();
  }

private:
  void update() {
    if (!pending)
      return;
    const auto& gold = history[nbp::baseCurrency];
    const auto& fx   = history[request.currency];
    if (!gold.from.isValid() || gold.from > request.from) {
      fetch(nbp::baseCurrency, gold.from);
      return;
    }
    const bool convert = request.currency != nbp::baseCurrency;
    if (convert && (!fx.from.isValid() || fx.from > request.from.addDays(-nbp::maxRateAgeDays))) {
      fetch(request.currency, fx.from);
      return;
    }
    cancel();
    pending = false;
    const auto prices =
        nbp::convert(gold.prices, request.from, grams, convert ? &fx.prices : nullptr);
    if (prices.isEmpty()) {
      emit failed("Brak wystarczających notowań lub kursów NBP dla tego zakresu.");
      return;
    }
    emit ready(title, attribution, prices);
  }

  void cancel() {
    if (!active)
      return;
    active->disconnect(this);
    active->abort();
    active->deleteLater();
    active = nullptr;
  }

  void fetch(const QString& code, QDate covered) {
    if (active && activeCode == code)
      return;
    cancel();
    if (spacing.isActive())
      return;
    const QDate end  = covered.isValid() ? covered.addDays(-1) : request.to;
    const QDate from = end.addDays(1 - maxRequestDays);
    const QString path =
        code == nbp::baseCurrency
            ? goldPath
            : QString(ratesPath).arg(QString(nbp::rateTable).toLower(), code.toLower());
    const QUrl url(
        QString(endpoint).arg(path, from.toString(Qt::ISODate), end.toString(Qt::ISODate)));
    QNetworkRequest query(url);
    query.setTransferTimeout(timeoutMs);
    activeCode = code;
    active     = network.get(query);
    spacing.start(requestIntervalMs);
    connect(active, &QNetworkReply::finished, this, [this, reply = active, code, from, end] {
      active = nullptr;
      reply->deleteLater();
      const auto rows = nbp::parse(reply->readAll(), code, from, end);
      if (reply->error() != QNetworkReply::NoError || rows.isEmpty()) {
        pending = false;
        emit failed(reply->error() != QNetworkReply::NoError
                        ? "Błąd NBP: " + reply->errorString()
                        : "NBP: nieprawidłowe lub puste dane.");
        return;
      }
      history[code].prices.insert(rows);
      history[code].from = from;
      update();
    });
  }

  QNetworkAccessManager& network;
  QTimer spacing;
  QMap<QString, History> history;
  PriceRequest request;
  QNetworkReply* active = nullptr;
  QString activeCode;
  double grams = 0;
  bool pending = false;
};

} // namespace

std::unique_ptr<PriceSource> createSource(const QString& source, const QString& instrument,
                                          QNetworkAccessManager& network) {
  if (source != sourceId)
    throw std::runtime_error("source: " + source.toStdString());
  if (instrument != instrumentId)
    throw std::runtime_error("instrument: " + instrument.toStdString());
  return std::make_unique<NbpGold>(network);
}
