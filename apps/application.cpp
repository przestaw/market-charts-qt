#include "mainwindow.hpp"
#include "price_source.hpp"
#include "settings.hpp"

#include <QApplication>
#include <QFile>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <stdexcept>

namespace {
constexpr auto configName = "market-charts.yaml";

Settings readSettings() {
  QFile file(QCoreApplication::applicationDirPath() + "/" + configName);
  if (!file.open(QIODevice::ReadOnly))
    throw std::runtime_error(file.errorString().toStdString());
  return parseSettings(file.readAll());
}
} // namespace

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  QNetworkAccessManager network;
  try {
    const auto settings = readSettings();
    auto source         = createSource(settings.source, settings.instrument, network);
    MainWindow window(*source, settings);
    window.show();
    return app.exec();
  } catch (const std::exception& error) {
    QMessageBox::critical(nullptr, configName, QString::fromUtf8(error.what()));
    return 1;
  }
}
