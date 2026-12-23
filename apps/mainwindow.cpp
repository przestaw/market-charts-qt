#include "mainwindow.hpp"

#include "settings.hpp"

#include <QDateTime>
#include <QDateTimeAxis>
#include <QLineSeries>
#include <QPushButton>
#include <QValueAxis>
#include <algorithm>
#include <stdexcept>

namespace {

constexpr auto background       = "#141414";
constexpr auto border           = "#966917";
constexpr auto seriesColor      = "#4ade80";
constexpr auto labelColor       = "#dfdfdf";
constexpr auto gridColor        = "#303030";
constexpr auto shortDate        = "dd.MM";
constexpr auto longDate         = "MM.yyyy";
constexpr auto fullDate         = "dd.MM.yyyy";
constexpr int daysPerYear       = 365;
constexpr int tickCount         = 6;
constexpr int lineWidth         = 2;
constexpr int decimals          = 2;
constexpr int minObservations   = 2;
constexpr double minMargin      = 0.01;
constexpr double marginFraction = 0.1;

void selectValue(QComboBox* box, const QString& value) {
  const int index = box->findText(value);
  if (index < 0)
    throw std::runtime_error((box->accessibleName() + ": " + value).toStdString());
  box->setCurrentIndex(index);
}

} // namespace

MainWindow::MainWindow(PriceSource& provider, const Settings& settings) : source(provider) {
  ui.setupUi(this);
  for (const auto& range : ranges)
    ui.range->addItem(range.name);
  ui.currency->addItems(source.currencies());
  ui.unit->addItems(source.units());
  selectValue(ui.range, settings.range);
  selectValue(ui.currency, settings.currency);
  selectValue(ui.unit, settings.unit);
  setupChart();
  connect(&source, &PriceSource::failed, this, [this](const QString& message) {
    ui.refresh->setEnabled(true);
    ui.status->setText(message);
  });
  connect(&source, &PriceSource::ready, this, &MainWindow::showPrices);
  for (auto* box : {ui.range, ui.currency, ui.unit}) {
    connect(box, &QComboBox::currentTextChanged, this, [this] { load(); });
  }
  connect(ui.refresh, &QPushButton::clicked, this, [this] { load(true); });
  load();
}

void MainWindow::setupChart() {
  ui.chartView->setRenderHint(QPainter::Antialiasing);
  auto* chart = ui.chartView->chart();
  chart->legend()->hide();
  chart->setLocale(QLocale(QLocale::Polish));
  chart->setLocalizeNumbers(true);
  chart->setBackgroundBrush(QColor(background));
  chart->setBackgroundPen(QPen(QColor(border)));
  line = new QLineSeries;
  chart->addSeries(line);
  line->setPen(QPen(QColor(seriesColor), lineWidth));
  dates = new QDateTimeAxis;
  dates->setFormat(shortDate);
  dates->setTickCount(tickCount);
  values = new QValueAxis;
  values->setLabelFormat("%." + QString::number(decimals) + "f");
  chart->addAxis(dates, Qt::AlignBottom);
  chart->addAxis(values, Qt::AlignRight);
  for (auto* axis : chart->axes()) {
    line->attachAxis(axis);
    axis->setLabelsColor(QColor(labelColor));
    axis->setGridLineColor(QColor(gridColor));
  }
}

void MainWindow::showPrices(const QString& title, const QString& attribution,
                            const DailyPrices& prices) {
  const auto numberLocale = ui.chartView->chart()->locale();
  ui.refresh->setEnabled(true);
  if (prices.size() < minObservations) {
    ui.status->setText("Za mało notowań do wyświetlenia wykresu.");
    return;
  }
  QList<QPointF> points;
  points.reserve(prices.size());
  for (auto it = prices.begin(); it != prices.end(); ++it)
    points.emplaceBack(static_cast<double>(it.key().startOfDay().toMSecsSinceEpoch()), it.value());
  const auto [low, high] = std::ranges::minmax_element(points, {}, &QPointF::y);
  const double margin    = std::max(minMargin, (high->y() - low->y()) * marginFraction);
  line->replace(points);
  dates->setRange(prices.firstKey().startOfDay(), prices.lastKey().startOfDay());
  dates->setFormat(dates->min().daysTo(dates->max()) > daysPerYear ? longDate : shortDate);
  values->setRange(low->y() - margin, high->y() + margin);
  ui.price->setText(QString("%1   %2 %3 / %4")
                        .arg(title, numberLocale.toString(prices.last(), 'f', decimals),
                             ui.currency->currentText(), ui.unit->currentText()));
  ui.status->setText(QString("%1  ·  %2 cen dziennych  ·  %3 – %4")
                         .arg(attribution)
                         .arg(points.size())
                         .arg(dates->min().toString(fullDate), dates->max().toString(fullDate)));
}

void MainWindow::load(bool refresh) {
  line->clear();
  ui.price->clear();
  ui.status->setText("Pobieranie danych…");
  ui.refresh->setEnabled(false);
  const auto today  = QDate::currentDate();
  const auto& range = ranges.at(static_cast<size_t>(ui.range->currentIndex()));
  source.load({range.start(today, source.firstDate()), today, ui.currency->currentText(),
               ui.unit->currentText()},
              refresh);
}
