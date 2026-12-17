#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPalette>
#include <QColor>
#include <QMessageBox>
#include <QProcess>
#include <pwd.h>
#include <unistd.h>
#include <curl/curl.h>
#include "gui/MainWindow.h"
#include "gui/UnlockDialog.h"
#include "storage/Storage.h"

using namespace std;

QString findPsql() {
  QDir postgres("/usr/lib/postgresql");
  QString client = QFileInfo("/usr/bin/psql").canonicalFilePath();
  int latest = 0;

  for (const QString& name : postgres.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
    int version = name.toInt();
    QFileInfo file(postgres.filePath(name + "/bin/psql"));

    if (version <= latest || !file.isFile() || !file.isExecutable()) continue;
    if (file.canonicalFilePath().endsWith("/pg_wrapper")) continue;

    latest = version;
    client = file.filePath();
  }

  if (client.endsWith("/pg_wrapper")) return "";
  return client;
}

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

  passwd* user = getpwuid(getuid());
  if (!user || getuid() == 0) {
    QMessageBox::critical(nullptr, "Kea", "Запустите программу от обычного пользователя Linux");
    return 1;
  }

  QString account = QString::fromLocal8Bit(user->pw_name);
  QString role = account;
  role.replace("\\", "\\\\").replace("'", "\\'");
  string database = "host=/run/postgresql port=5432 requirepeer=postgres "
                    "dbname=kea_analyzer connect_timeout=5 user='" + role.toStdString() + "'";
  Storage storage(database);

  if (!storage.isConnected()) {
    if (PQping(database.c_str()) != PQPING_OK) {
      QMessageBox::critical(nullptr, "PostgreSQL", "Локальный сервер PostgreSQL недоступен. Проверьте службу и порт 5432");
      return 1;
    }

    QMessageBox::StandardButton answer = QMessageBox::question(
      nullptr, "Первый запуск",
      "Настроить хранилище Kea для пользователя " + account + "?",
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No
    );

    if (answer != QMessageBox::Yes) return 0;

    QString client = findPsql();
    if (client.isEmpty()) {
      QMessageBox::critical(nullptr, "PostgreSQL", "Установите клиент PostgreSQL (psql)");
      return 1;
    }

    int result = QProcess::execute("/usr/bin/pkexec", {
      "--user", "postgres", client, "-X", "-w", "-q",
      "-d", "host=/run/postgresql port=5432 requirepeer=postgres dbname=postgres connect_timeout=5",
      "-v", "ON_ERROR_STOP=1", "-v", "account=" + account,
      "-f", "/usr/share/kea-analyzer/sql/setup.sql"
    });

    if (result != 0) {
      QMessageBox::critical(nullptr, "PostgreSQL", "Не удалось настроить хранилище Kea");
      return 1;
    }

    storage.reconnect();
    if (!storage.isConnected()) {
      QMessageBox::critical(nullptr, "PostgreSQL", "Проверьте права на базу kea_analyzer и локальную аутентификацию peer");
      return 1;
    }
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
