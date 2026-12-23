#pragma once

#include "price_source.hpp"
#include "ui_mainwindow.h"

class QDateTimeAxis;
class QValueAxis;
class QLineSeries;
struct Settings;

class MainWindow final : public QWidget {
public:
  MainWindow(PriceSource& source, const Settings& settings);

private:
  void setupChart();
  void showPrices(const QString& title, const QString& attribution, const DailyPrices& prices);
  void load(bool refresh = false);
  Ui::MainWindow ui;
  PriceSource& source;
  QLineSeries* line;
  QDateTimeAxis* dates;
  QValueAxis* values;
};
