#include <QApplication>
#include <QFile>
#include <QPalette>
#include <QColor>
#include <QMessageBox>
#include <QInputDialog>
#include <QLineEdit>
#include <curl/curl.h>
#include "gui/MainWindow.h"
#include "gui/UnlockDialog.h"
#include "storage/Storage.h"

using namespace std;

int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  app.setStyle("Fusion");

  QPalette palette;
  palette.setColor(QPalette::Window, QColor("#0a0a0a"));
  palette.setColor(QPalette::WindowText, QColor("#e0e0e0"));
  palette.setColor(QPalette::Base, QColor("#141414"));
  palette.setColor(QPalette::AlternateBase, QColor("#191919"));
  palette.setColor(QPalette::Text, QColor("#e0e0e0"));
  palette.setColor(QPalette::Button, QColor("#1c1c1c"));
  palette.setColor(QPalette::ButtonText, QColor("#e0e0e0"));
  palette.setColor(QPalette::Highlight, QColor("#454545"));
  palette.setColor(QPalette::HighlightedText, QColor("#ffffff"));
  palette.setColor(QPalette::Disabled, QPalette::Text, QColor("#777777"));
  palette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#777777"));
  app.setPalette(palette);

  QFile styleFile(":/dark.qss");
  if (styleFile.open(QIODevice::ReadOnly)) {
    app.setStyleSheet(QString::fromUtf8(styleFile.readAll()));
  }

  Storage storage("host=/var/run/postgresql dbname=kea_analyzer connect_timeout=5");

  if (!storage.isConnected()) {
    QMessageBox::critical(
      nullptr,
      "Ошибка PostgreSQL",
      QString::fromStdString(storage.getError())
    );

    return 1;
  }

  try {
    UnlockDialog dialog(storage);

    if (dialog.exec() != QDialog::Accepted) {
      return 0;
    }
  } catch (const exception&) {
    QMessageBox::critical(nullptr, "Ошибка", "Не удалось открыть хранилище");

    return 1;
  }

  if (!storage.isUnlocked()) {
    QMessageBox::critical(nullptr, "Ошибка", "Хранилище заблокировано");
    return 1;
  }

  if (curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) {
    QMessageBox::critical(nullptr, "Ошибка", "Не удалось инициализировать libcurl");
    return 1;
  }

  int result = 1;

  try {
    MainWindow window(storage);
    window.show();
    result = app.exec();
  } catch (const exception& error) {
    QMessageBox::critical(nullptr, "Ошибка хранилища", QString::fromUtf8(error.what()));
  }

  curl_global_cleanup();
  return result;
}
