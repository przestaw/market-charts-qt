#pragma once

#include <QDate>
#include <QMap>
#include <QObject>
#include <QStringList>
#include <memory>

class QNetworkAccessManager;
using DailyPrices = QMap<QDate, double>;

struct PriceRequest {
  QDate from;
  QDate to;
  QString currency;
  QString unit;
};

class PriceSource : public QObject {
  Q_OBJECT

public:
  virtual QDate firstDate() const                              = 0;
  virtual QStringList currencies() const                       = 0;
  virtual QStringList units() const                            = 0;
  virtual void load(const PriceRequest& request, bool refresh) = 0;

signals:
  void ready(const QString& title, const QString& attribution, const DailyPrices& prices);
  void failed(const QString& message);
};

std::unique_ptr<PriceSource> createSource(const QString& source, const QString& instrument,
                                          QNetworkAccessManager& network);
