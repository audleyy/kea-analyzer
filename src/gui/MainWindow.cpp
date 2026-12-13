#include "MainWindow.h"
#include "HistoryDialog.h"
#include "report/ReportExporter.h"
#include "report/ReportFile.h"
#include "core/ScanEngine.h"
#include "analysis/ActiveAnalyzer.h"

#include <QHeaderView>
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QFileDialog>
#include <QStringList>
#include <QMessageBox>
#include <QUrl>
#include <QCloseEvent>
#include <QtConcurrent/QtConcurrentRun>
#include <exception>

using namespace std;

MainWindow::MainWindow(Storage& storage) : storage(storage) {
  ui.setupUi(this);

  ui.targetTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  ui.targetTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
  ui.targetTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
  ui.findingTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  ui.findingTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
  ui.findingTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
  ui.findingTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);

  targets = storage.loadTargets();
  refreshTargets();

  statusBar()->showMessage("Готов к работе | Хранилище разблокировано");

  connect(ui.addButton, &QPushButton::clicked, this, &MainWindow::addTarget);
  connect(ui.editButton, &QPushButton::clicked, this, &MainWindow::editTarget);
  connect(ui.deleteButton, &QPushButton::clicked, this, &MainWindow::deleteTarget);
  connect(ui.targetTable, &QTableWidget::itemSelectionChanged, this, &MainWindow::selectTarget);
  connect(ui.goToScanButton, &QPushButton::clicked, this, [this]() {
    ui.mainTabs->setCurrentWidget(ui.scanTab);
  });
  connect(ui.targetTable, &QTableWidget::cellDoubleClicked, this, [this](int, int) {
    if (!scanning && selectedRow() >= 0) ui.mainTabs->setCurrentWidget(ui.scanTab);
  });
  connect(ui.scanButton, &QPushButton::clicked, this, &MainWindow::startScan);
  connect(ui.manualXssButton, &QPushButton::clicked, this, &MainWindow::manualXssCheck);
  connect(ui.exportButton, &QPushButton::clicked, this, &MainWindow::exportReport);
  connect(ui.historyButton, &QPushButton::clicked, this, &MainWindow::openHistory);
  connect(ui.cancelButton, &QPushButton::clicked, this, &MainWindow::cancelScan);
  connect(ui.pageSelect, &QComboBox::currentIndexChanged, this, &MainWindow::showPage);
  connect(&progressTimer, &QTimer::timeout, this, &MainWindow::updateProgress);
  connect(&watcher, &QFutureWatcher<ScanReport>::finished, this, &MainWindow::finishScan);
}

MainWindow::~MainWindow() {
  progress.cancel();
  progressTimer.stop();
  try {
    watcher.waitForFinished();
  } catch (...) {
  }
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

  try {
    target.id = storage.addTarget(target);
  } catch (const exception& error) {
    QMessageBox::warning(this, "Ошибка хранилища", QString::fromUtf8(error.what()));
    return;
  }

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

  try {
    storage.updateTarget(target);
  } catch (const exception& error) {
    QMessageBox::warning(this, "Ошибка хранилища", QString::fromUtf8(error.what()));
    return;
  }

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

  try {
    storage.deleteTarget(targets.get(row).id);
  } catch (const exception& error) {
    QMessageBox::warning(this, "Ошибка хранилища", QString::fromUtf8(error.what()));
    return;
  }

  targets.remove(row);
  refreshTargets();
  ui.nameInput->clear();
  ui.urlInput->clear();
  ui.permissionCheck->setChecked(false);
  statusBar()->showMessage("Цель удалена");
}

void MainWindow::selectTarget() {
  ui.permissionCheck->setChecked(false);
  ui.activeCheck->setChecked(false);

  int row = selectedRow();

  bool selected = row >= 0 && row < ui.targetTable->rowCount();
  ui.goToScanButton->setEnabled(selected && !scanning);

  if (!selected) {
    ui.selectedTargetLabel->setText("Выберите цель на вкладке «Цели».");
    return;
  }

  const Target& target = targets.get(row);
  ui.nameInput->setText(QString::fromStdString(target.name));
  ui.urlInput->setText(QString::fromStdString(target.url));
  ui.selectedTargetLabel->setText(QString::fromStdString(target.name + "\n" + target.url));
}

void MainWindow::setScanning(bool active) {
  scanning = active;
  ui.targetTable->setEnabled(!active);
  ui.goToScanButton->setEnabled(!active && selectedRow() >= 0);
  ui.nameInput->setEnabled(!active);
  ui.urlInput->setEnabled(!active);
  ui.addButton->setEnabled(!active);
  ui.editButton->setEnabled(!active);
  ui.deleteButton->setEnabled(!active);
  ui.timeoutInput->setEnabled(!active);
  ui.depthInput->setEnabled(!active);
  ui.activeCheck->setEnabled(!active);
  ui.maxPagesInput->setEnabled(!active);
  ui.delayInput->setEnabled(!active);
  ui.cancelButton->setEnabled(active);
  ui.pageSelect->setEnabled(!active && !report.pages.isEmpty());
  ui.permissionCheck->setEnabled(!active);
  ui.scanButton->setEnabled(!active);
  ui.mainTabs->setTabEnabled(ui.mainTabs->indexOf(ui.targetsTab), !active);
  ui.mainTabs->setTabEnabled(ui.mainTabs->indexOf(ui.resultsTab), !active);
  ui.historyButton->setEnabled(!active);
  ui.exportButton->setEnabled(!active && reportReady);
  ui.manualXssButton->setEnabled(!active && reportReady);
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
  ScanSettings settings;
  settings.timeout = ui.timeoutInput->value();
  settings.depth = ui.depthInput->value();
  settings.maxPages = ui.maxPagesInput->value();
  settings.delay = ui.delayInput->value();
  settings.active = ui.activeCheck->isChecked();

  if (settings.active && QMessageBox::question(this, "Активная проверка",
      "Будут отправлены дополнительные запросы к исходному URL. Проверки SQL и XSS выполняются только на локальном стенде. Продолжить?") != QMessageBox::Yes) return;

  scanRecord = ScanRecord{};
  scanRecord.target = targets.get(row);
  scanRecord.settings = settings;
  scanRecord.startedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs).toStdString();
  reportReady = false;

  progress.reset();
  report = ScanReport{};
  ui.mainTabs->setCurrentWidget(ui.scanTab);
  setScanning(true);
  ui.scanStateLabel->setText("Сканирование началось");

  ui.permissionCheck->setChecked(false);
  ui.activeCheck->setChecked(false);
  ui.pageSelect->clear();
  ui.findingTable->setRowCount(0);
  ui.responseView->clear();
  ui.bodyView->clear();
  ui.resultLabel->setText("Проверяется: " + QString::fromStdString(url));
  ui.scanProgress->setRange(0, 1);
  ui.scanProgress->setValue(0);
  statusBar()->showMessage("Сканирование началось");

  progressTimer.start(150);
  watcher.setFuture(QtConcurrent::run([url, settings, this]() {
    ScanEngine engine;
    return engine.scan(url, settings, progress);
  }));
}

void MainWindow::cancelScan() {
  if (!scanning) return;

  progress.cancel();
  ui.cancelButton->setEnabled(false);
  ui.scanStateLabel->setText("Остановка сканирования...");
  statusBar()->showMessage("Остановка сканирования...");
}

void MainWindow::updateProgress() {
  int completed, scheduled, probes;
  progress.getCounts(completed, scheduled, probes);

  ui.scanProgress->setRange(0, scheduled > 0 ? scheduled : 1);
  ui.scanProgress->setValue(completed);

  if (scanning && !progress.isCancelled()) {
    QString message = "Проверено: " + QString::number(completed) +
      " | В очереди: " + QString::number(scheduled - completed) +
      " | Активных запросов: " + QString::number(probes);

    ui.scanStateLabel->setText(message);
    statusBar()->showMessage(message);
  }
}

void MainWindow::finishScan() {
  progressTimer.stop();
  updateProgress();
  setScanning(false);

  try {
    report = watcher.result();
  } catch (...) {
    report = ScanReport{};
    report.error = "Проверка завершилась с ошибкой";
  }

  if (!report.error.empty()) ui.scanStateLabel->setText("Проверка завершилась с ошибкой");
  else if (report.cancelled) ui.scanStateLabel->setText("Проверка отменена");
  else ui.scanStateLabel->setText("Проверка завершена");

  scanRecord.finishedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs).toStdString();
  showReport();

  try {
    scanRecord.id = storage.saveScan(scanRecord.target, scanRecord.settings, report, scanRecord.startedAt);
    statusBar()->showMessage("Результат сохранен | Проверка #" + QString::number(scanRecord.id));
  } catch (const exception& error) {
    statusBar()->showMessage("Результат не сохранен в историю");
    QMessageBox::warning(this, "Ошибка хранилища", QString::fromUtf8(error.what()));
  }
}

void MainWindow::openHistory() {
  if (scanning) return;

  try {
    Array<ScanRecord> records = storage.loadHistory();
    HistoryDialog dialog(records, this);

    if (dialog.exec() != QDialog::Accepted) return;

    int id = dialog.getSelectedId();
    for (size_t i = 0; i < records.length(); i++) {
      if (records.get(i).id != id) continue;

      report = storage.loadScan(id);
      scanRecord = records.get(i);
      showReport("История #" + QString::number(id) + " | ");

      statusBar()->showMessage("Загружена проверка #" + QString::number(id));

      return;
    }

    throw runtime_error("Проверка не найдена");
  } catch (const exception& error) {
    QMessageBox::warning(this, "Ошибка хранилища", QString::fromUtf8(error.what()));
  }
}

void MainWindow::exportReport() {
  if (scanning || !reportReady) return;

  if (QMessageBox::warning(this, "Экспорт отчета",
      "Отчет будет сохранен вне защищенного хранилища без шифрования. "
      "Не передавайте его посторонним. Продолжить?",
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;

  QFileDialog dialog(this, "Сохранить отчет");
  dialog.setOption(QFileDialog::DontUseNativeDialog);
  dialog.setAcceptMode(QFileDialog::AcceptSave);
  dialog.setNameFilters({"HTML (*.html)", "PDF (*.pdf)"});
  dialog.setDefaultSuffix("html");
  dialog.selectFile("kea-report");

  connect(&dialog, &QFileDialog::filterSelected, &dialog, [&dialog](const QString& filter) {
    dialog.setDefaultSuffix(filter.startsWith("PDF") ? "pdf" : "html");
  });

  if (dialog.exec() != QDialog::Accepted) return;

  QString path = dialog.selectedFiles().value(0);
  if (path.isEmpty()) return;

  try {
    ReportExporter exporter;
    ReportFile file;

    file.save(path, exporter.toHtml(scanRecord, report));
    statusBar()->showMessage("Отчет сохранен");
  } catch (const exception& error) {
    QMessageBox::warning(this, "Ошибка экспорта", QString::fromUtf8(error.what()));
  }
}

void MainWindow::manualXssCheck() {
  if (scanning || !reportReady) return;

  int index = ui.pageSelect->currentIndex();
  int row = ui.findingTable->currentRow();

  if (index < 0 || index >= ui.pageSelect->count() || row < 0) {
    statusBar()->showMessage("Выберите признак XSS в таблице");
    return;
  }

  const ScanResult& page = report.pages.get(index);

  if (row >= ui.findingTable->rowCount() || !ui.findingTable->item(row, 0) ||
      !ui.findingTable->item(row, 0)->isSelected()) return;

  const Finding& finding = page.findings.get(row);

  if (finding.category != "XSS" || finding.method != "Активный" ||
      (finding.title != "Повторяемый признак внедрения HTML-разметки" &&
       finding.title != "Подтверждено внедрение HTML-разметки")) {
    statusBar()->showMessage("Выберите повторяемый признак внедрения HTML-разметки");
    return;
  }

  string prefix = "Параметр ";
  size_t end = finding.evidence.find(':', prefix.size());

  if (finding.evidence.rfind(prefix, 0) != 0 || end == string::npos) return;

  if (page.response.body.find("KEA-XSS-CHECK") != string::npos) {
    statusBar()->showMessage("Контрольная строка уже присутствует в исходном ответе");
    return;
  }

  string name = finding.evidence.substr(prefix.size(), end - prefix.size());
  ActiveAnalyzer analyzer;
  string url = analyzer.manualXssUrl(page.response.url, name);

  if (url.empty()) {
    statusBar()->showMessage("Ручная проверка разрешена только на локальном стенде");
    return;
  }

  QMessageBox dialog(this);
  dialog.setWindowTitle("Ручное подтверждение XSS");
  dialog.setTextFormat(Qt::PlainText);
  dialog.setText("Только для собственного локального тестового стенда. "
    "Сначала проверьте, что заголовок исходной страницы отличается от KEA-XSS-CHECK. "
    "Откройте скопированный URL в отдельном профиле браузера. "
    "Если заголовок вкладки изменится на KEA-XSS-CHECK, тестовый JavaScript выполнился. "
    "Приложение не открывает браузер и не отмечает результат подтвержденным автоматически.");
  dialog.setDetailedText(QString::fromStdString(url));
  QPushButton* copyButton = dialog.addButton("Копировать URL", QMessageBox::ActionRole);
  dialog.addButton(QMessageBox::Close);
  dialog.exec();

  if (dialog.clickedButton() == copyButton) {
    QApplication::clipboard()->setText(QString::fromStdString(url));
    statusBar()->showMessage("Тестовый URL скопирован");
  }
}

void MainWindow::showReport(const QString& prefix) {
  reportReady = true;
  ui.exportButton->setEnabled(!scanning);
  ui.manualXssButton->setEnabled(!scanning);

  int findings = 0;
  int errors = 0;
  ui.pageSelect->blockSignals(true);
  ui.pageSelect->clear();
  ui.findingTable->setRowCount(0);
  ui.responseView->clear();
  ui.bodyView->clear();

  for (size_t i = 0; i < report.pages.length(); i++) {
    const ScanResult& page = report.pages.get(i);
    const HttpResponse& response = page.response;
    findings += page.findings.length();

    if (!response.error.empty()) errors++;

    QString item = QString::fromStdString(response.url) + " | Глубина: " +
      QString::number(page.depth) + " | " +
      (response.error.empty() ? QString::number(response.statusCode) : QString("Ошибка"));

    ui.pageSelect->addItem(item);
  }

  ui.pageSelect->setCurrentIndex(report.pages.isEmpty() ? -1 : 0);
  ui.pageSelect->blockSignals(false);
  ui.pageSelect->setEnabled(!report.pages.isEmpty());

  QString summary = prefix;

  if (!report.error.empty()) summary += "Ошибка: " + QString::fromStdString(report.error);
  else if (report.cancelled) summary += "Сканирование отменено";
  else summary += "Сканирование завершено";
  summary += " | Страниц: " + QString::number(ui.pageSelect->count()) +
    " | Признаков: " + QString::number(findings) + " | Ошибок: " + QString::number(errors) +
    " | Активных запросов: " + QString::number(report.activeRequests);

  if (report.error.empty() && !report.cancelled && findings == 0) summary += " | Отсутствие признаков не гарантирует безопасность";

  ui.resultLabel->setText(summary);

  showPage(ui.pageSelect->currentIndex());
  ui.mainTabs->setCurrentWidget(ui.resultsTab);
}

void MainWindow::showPage(int index) {
  if (index < 0 || index >= ui.pageSelect->count()) return;

  const ScanResult& page = report.pages.get(index);
  const HttpResponse& response = page.response;
  int count = page.findings.length();

  QString headers = "URL: " + QString::fromStdString(response.url) + "\n";
  headers += "Протокол: " + QString::fromStdString(response.scheme) + "\n";
  headers += "HTTP-код: " + QString::number(response.statusCode) + "\n";
  headers += "Глубина: " + QString::number(page.depth) + "\n";
  headers += "Время запроса: " + QString::number(response.requestTime, 'f', 3) + " с\n";
  if (!response.error.empty()) headers += "Ошибка: " + QString::fromStdString(response.error) + "\n";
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
    const Finding& finding = page.findings.get(i);

    ui.findingTable->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(finding.category)));

    ui.findingTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(finding.title)));

    ui.findingTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(finding.evidence)));
    ui.findingTable->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(finding.method)));
  }
  ui.findingTable->resizeRowsToContents();

}

void MainWindow::closeEvent(QCloseEvent* event) {
  if (scanning) {
    cancelScan();
    statusBar()->showMessage("Дождитесь остановки сканирования перед выходом");
    event->ignore();
    
    return;
  }
  event->accept();
}

