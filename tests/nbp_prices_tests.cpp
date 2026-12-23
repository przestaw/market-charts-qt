#include "nbp_prices.hpp"
#include "settings.hpp"

#include <QCoreApplication>
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace {
const QByteArray body =
    R"([{"data":"2026-11-12","cena":513.76},{"data":"2026-11-13","cena":503.01}])";

class Reply final : public QNetworkReply {
public:
  explicit Reply(QObject* owner) : QNetworkReply(owner) { open(ReadOnly); }
  void abort() override {
    setError(OperationCanceledError, "cancelled");
    emit finished();
  }
  void complete() {
    setFinished(true);
    emit finished();
  }

private:
  qint64 readData(char* buffer, qint64 size) override {
    const auto count = std::min<qint64>(size, data.size());
    if (!count)
      return -1;
    std::memcpy(buffer, data.constData(), static_cast<size_t>(count));
    data.remove(0, count);
    return count;
  }
  QByteArray data = body;
};

class Network final : public QNetworkAccessManager {
public:
  QList<QUrl> urls;
  Reply* last = nullptr;
  QEventLoop waitForFx;

private:
  QNetworkReply* createRequest(Operation, const QNetworkRequest& request, QIODevice*) override {
    urls.append(request.url());
    last = new Reply(this);
    if (urls.size() == 2)
      waitForFx.quit();
    return last;
  }
};

bool changeDuringFxLookup() {
  Network network;
  auto source = createSource("nbp", "gold", network);
  PriceRequest request{QDate(2026, 11, 12), QDate(2026, 11, 13), "USD", "1 g"};
  DailyPrices result;
  int errors = 0;
  QObject::connect(
      source.get(), &PriceSource::ready,
      [&](const QString&, const QString&, const DailyPrices& prices) { result = prices; });
  QObject::connect(source.get(), &PriceSource::failed, [&](const QString&) { ++errors; });
  source->load(request, false);
  if (!network.last)
    return false;
  network.last->complete();
  QTimer::singleShot(5000, &network.waitForFx, &QEventLoop::quit);
  network.waitForFx.exec();
  if (network.urls.size() != 2 || !network.urls.last().path().contains("/usd/"))
    return false;
  request.currency = "PLN";
  source->load(request, false);
  if (errors || result.size() != 2 || result.last() != 503.01)
    return false;
  request.unit = "1 oz";
  source->load(request, false);
  return !errors && network.urls.size() == 2 && qFuzzyCompare(result.last(), 503.01 * 31.1034768);
}
} // namespace

int main(int argc, char** argv) {
  QCoreApplication app(argc, argv);
  Network network;
  if (!changeDuringFxLookup())
    return 6;
  for (const auto& key : {std::pair{"other", "gold"}, std::pair{"nbp", "other"}}) {
    try {
      createSource(key.first, key.second, network);
      return 7;
    } catch (const std::runtime_error&) {
      continue;
    }
  }
  const QDate from(2026, 11, 12);
  const QDate to(2026, 11, 13);
  const auto gold   = nbp::parse(body, "PLN", from, to);
  const auto series = nbp::convert(gold, from, 1, nullptr);
  if (series.size() != 2 || series.first() != 513.76 || series.last() != 503.01
      || series.lastKey() != to) {
    return 1;
  }
  if (!nbp::parse(body, "PLN", to, to).isEmpty()
      || !nbp::parse(QByteArray(body).replace("503.01", "null"), "PLN", from, to).isEmpty()
      || !nbp::parse(QByteArray(body).replace("11-13", "11-12"), "PLN", from, to).isEmpty()) {
    return 2;
  }
  const QByteArray fx =
      R"({"table":"A","code":"USD","rates":[{"effectiveDate":"2026-11-12","mid":4}]})";
  const auto rates     = nbp::parse(fx, "USD", from, to);
  const auto converted = nbp::convert(gold, to, 100, &rates);
  if (converted.size() != 1 || converted.first() != 12575.25
      || !nbp::parse(fx, "EUR", from, to).isEmpty())
    return 3;
  for (const auto date : {to.addDays(1), from.addDays(-8)}) {
    const DailyPrices invalid{{date, 4.0}};
    if (!nbp::convert(gold, from, 1, &invalid).isEmpty())
      return 4;
  }
  const auto start = [](QDate today, const QString& name) {
    for (const auto& range : ranges)
      if (name == range.name)
        return range.start(today, {});
    return QDate{};
  };
  if (start(QDate(2026, 12, 23), "6M") != QDate(2026, 6, 23)
      || start(QDate(2024, 3, 31), "1M") != QDate(2024, 2, 29))
    return 5;
  const QByteArray yaml = "source: nbp\ninstrument: gold\nrange: 1Y\ncurrency: USD\nunit: 1 oz\n";
  const auto settings   = parseSettings(yaml);
  if (settings.instrument != "gold" || settings.currency != "USD" || settings.unit != "1 oz")
    return 8;
  try {
    parseSettings(QByteArray(yaml).replace("source: nbp", "source: 42"));
    return 9;
  } catch (const std::runtime_error&) {
    return 0;
  }
}
