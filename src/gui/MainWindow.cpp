#include "MainWindow.h"
#include "core/ScanEngine.h"

#include <QHeaderView>
#include <QMessageBox>
#include <QUrl>
#include <QCloseEvent>
#include <QtConcurrent/QtConcurrentRun>
#include <exception>

using namespace std;

MainWindow::MainWindow() {
  ui.setupUi(this);

  ui.targetTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  ui.targetTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
  ui.targetTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
  ui.findingTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

  statusBar()->showMessage("Готов к работе | Цели в памяти");

  connect(ui.addButton, &QPushButton::clicked, this, &MainWindow::addTarget);
  connect(ui.editButton, &QPushButton::clicked, this, &MainWindow::editTarget);
  connect(ui.deleteButton, &QPushButton::clicked, this, &MainWindow::deleteTarget);
  connect(ui.targetTable, &QTableWidget::itemSelectionChanged, this, &MainWindow::selectTarget);
  connect(ui.scanButton, &QPushButton::clicked, this, &MainWindow::startScan);
  connect(&watcher, &QFutureWatcher<ScanResult>::finished, this, &MainWindow::finishScan);
}

int MainWindow::selectedRow() {
  int row = ui.targetTable->currentRow();

  if (row < 0 || !ui.targetTable->item(row, 0) || !ui.targetTable->item(row, 0)->isSelected()) return -1;

  return row;
}

bool MainWindow::readTarget(Target& target) {
  QString name = ui.nameInput->text().trimmed();
  QUrl url(ui.urlInput->text().trimmed(), QUrl::StrictMode);

  if (name.isEmpty()) {
    statusBar()->showMessage("Введите название цели");

    return false;
  }
  if (!url.isValid() || url.host().isEmpty() ||
      (url.scheme() != "http" && url.scheme() != "https") ||
      !url.userInfo().isEmpty() || url.authority().contains('@')) {
    statusBar()->showMessage("Введите корректный HTTP(S)-адрес без учётных данных");

    return false;
  }

  url.setFragment(QString());
  target.name = name.toStdString();
  target.url = url.toEncoded().toStdString();

  return true;
}

void MainWindow::refreshTargets() {
  ui.targetTable->clearSelection();
  int count = targets.length();
  ui.targetTable->setRowCount(count);

  for (int i = 0; i < count; i++) {
    const Target& target = targets.get(i);

    ui.targetTable->setItem(i, 0, new QTableWidgetItem(QString::number(target.id)));

    ui.targetTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(target.name)));

    ui.targetTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(target.url)));
  }
}

void MainWindow::addTarget() {
  Target target;
  if (!readTarget(target)) return;

  target.id = nextId++;
  targets.pushBack(target);
  refreshTargets();
  ui.targetTable->selectRow(ui.targetTable->rowCount() - 1);
  statusBar()->showMessage("Цель добавлена");
}

void MainWindow::editTarget() {
  int row = selectedRow();

  if (row < 0) {
    statusBar()->showMessage("Выберите цель для изменения");
    return;
  }
  Target target = targets.get(row);
  if (!readTarget(target)) return;

  if (QMessageBox::question(this, "Изменение", "Сохранить изменения цели?") != QMessageBox::Yes) return;

  targets.replace(row, target);
  refreshTargets();
  ui.targetTable->selectRow(row);
  ui.permissionCheck->setChecked(false);
  statusBar()->showMessage("Цель изменена");
}

void MainWindow::deleteTarget() {
  int row = selectedRow();

  if (row < 0) {
    statusBar()->showMessage("Выберите цель для удаления");
    return;
  }

  if (QMessageBox::question(this, "Удаление", "Удалить выбранную цель?") != QMessageBox::Yes) return;

  targets.remove(row);
  refreshTargets();
  ui.nameInput->clear();
  ui.urlInput->clear();
  ui.permissionCheck->setChecked(false);
  statusBar()->showMessage("Цель удалена");
}

void MainWindow::selectTarget() {
  ui.permissionCheck->setChecked(false);

  int row = selectedRow();

  if (row < 0 || row >= ui.targetTable->rowCount()) return;

  ui.nameInput->setText(QString::fromStdString(targets.get(row).name));
  ui.urlInput->setText(QString::fromStdString(targets.get(row).url));
}

void MainWindow::setScanning(bool active) {
  scanning = active;
  ui.targetTable->setEnabled(!active);
  ui.nameInput->setEnabled(!active);
  ui.urlInput->setEnabled(!active);
  ui.addButton->setEnabled(!active);
  ui.editButton->setEnabled(!active);
  ui.deleteButton->setEnabled(!active);
  ui.timeoutInput->setEnabled(!active);
  ui.permissionCheck->setEnabled(!active);
  ui.scanButton->setEnabled(!active);
}

void MainWindow::startScan() {
  if (scanning) return;

  int row = selectedRow();

  if (row < 0) {
    statusBar()->showMessage("Сначала выберите цель");
    return;
  }

  if (!ui.permissionCheck->isChecked()) {
    statusBar()->showMessage("Подтвердите разрешение на проверку");
    return;
  }

  string url = targets.get(row).url;
  int timeout = ui.timeoutInput->value();
  setScanning(true);

  ui.permissionCheck->setChecked(false);
  ui.findingTable->setRowCount(0);
  ui.responseView->clear();
  ui.bodyView->clear();
  ui.resultLabel->setText("Проверяется: " + QString::fromStdString(url));
  statusBar()->showMessage("Выполняется запрос...");

  watcher.setFuture(QtConcurrent::run([url, timeout]() {
    ScanEngine engine;
    return engine.scan(url, timeout);
  }));
}

void MainWindow::finishScan() {
  setScanning(false);
  ScanResult result;

  try {
    result = watcher.result();
  } catch (const exception& error) {
    ui.resultLabel->setText("Ошибка: " + QString::fromUtf8(error.what()));
    statusBar()->showMessage("Проверка завершилась с ошибкой");

    return;
  } catch (...) {
    ui.resultLabel->setText("Неизвестная ошибка проверки");
    statusBar()->showMessage("Проверка завершилась с ошибкой");

    return;
  }

  const HttpResponse& response = result.response;
  int count = result.findings.length();

  QString summary = QString::fromStdString(response.url) + " | HTTP: " +
    QString::number(response.statusCode) + " | " +
    QString::number(response.requestTime, 'f', 3) + " с | Признаков: " +
    QString::number(count);

  if (!response.error.empty()) {
    summary += " | Ошибка: " + QString::fromStdString(response.error);
  } else if (result.findings.isEmpty()) {
    summary += " | Признаки не обнаружены (не гарантия безопасности)";
  }

  ui.resultLabel->setText(summary);

  QString headers = "URL: " + QString::fromStdString(response.url) + "\n";
  headers += "Протокол: " + QString::fromStdString(response.scheme) + "\n";
  headers += "HTTP-код: " + QString::number(response.statusCode) + "\n";
  headers += "Content-Type: " + QString::fromStdString(response.contentType) + "\n\n";

  for (size_t i = 0; i < response.headers.length(); i++) {
    const HttpHeader& header = response.headers.get(i);
    headers += QString::fromStdString(header.name + ": " + header.value) + "\n";
  }

  ui.responseView->setPlainText(headers);
  QString body = QString::fromStdString(response.body);

  if (response.truncated) body += "\n[Тело усечено до 1 МиБ]";
  if (body.isEmpty()) body = "[Нет сохранённого текстового тела]";

  ui.bodyView->setPlainText(body);

  ui.findingTable->setRowCount(count);
  for (int i = 0; i < count; i++) {
    const Finding& finding = result.findings.get(i);

    ui.findingTable->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(finding.category)));

    ui.findingTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(finding.title)));

    ui.findingTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(finding.evidence)));
  }
  ui.findingTable->resizeRowsToContents();

  if (response.error.empty()) statusBar()->showMessage("Проверка завершена");
  else statusBar()->showMessage("Проверка завершилась с сетевой ошибкой");
}

void MainWindow::closeEvent(QCloseEvent* event) {
  if (scanning) {
    statusBar()->showMessage("Дождитесь завершения запроса или тайм-аута перед выходом");
    event->ignore();
    
    return;
  }
  event->accept();
}

