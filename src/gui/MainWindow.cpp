#include "MainWindow.h"
#include "core/ScanEngine.h"
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QCheckBox>
#include <QSpinBox>
#include <QPlainTextEdit>
#include <QTabWidget>
#include <QStatusBar>
#include <QMessageBox>
#include <QUrl>
#include <QCloseEvent>
#include <QtConcurrent/QtConcurrentRun>
#include <exception>

using namespace std;

MainWindow::MainWindow() {
  setWindowTitle("Kea Analyzer");
  resize(1000, 700);
  setMinimumSize(720, 520);

  QWidget* central = new QWidget(this);
  setCentralWidget(central);
  QVBoxLayout* layout = new QVBoxLayout(central);
  layout->setContentsMargins(16, 16, 16, 12);
  layout->setSpacing(12);

  QLabel* title = new QLabel("KEA ANALYZER");
  title->setObjectName("title");
  layout->addWidget(title);

  QGroupBox* targetBox = new QGroupBox("Цели анализа (в памяти)");
  QVBoxLayout* targetLayout = new QVBoxLayout(targetBox);
  QFormLayout* form = new QFormLayout;
  nameInput = new QLineEdit;
  nameInput->setPlaceholderText("Например, Juice Shop");
  urlInput = new QLineEdit;
  urlInput->setPlaceholderText("http://localhost:3000");
  form->addRow("Название:", nameInput);
  form->addRow("URL:", urlInput);
  targetLayout->addLayout(form);

  QHBoxLayout* buttons = new QHBoxLayout;
  addButton = new QPushButton("Добавить");
  editButton = new QPushButton("Сохранить изменения");
  deleteButton = new QPushButton("Удалить");
  buttons->addWidget(addButton);
  buttons->addWidget(editButton);
  buttons->addWidget(deleteButton);
  buttons->addStretch();
  targetLayout->addLayout(buttons);

  targetTable = new QTableWidget(0, 3);
  targetTable->setHorizontalHeaderLabels({"ID", "Название", "URL"});
  targetTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  targetTable->setSelectionMode(QAbstractItemView::SingleSelection);
  targetTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  targetTable->verticalHeader()->hide();
  targetTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  targetTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
  targetTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
  targetTable->setMinimumHeight(100);
  targetLayout->addWidget(targetTable);
  layout->addWidget(targetBox, 1);

  QGroupBox* scanBox = new QGroupBox("Пассивная проверка одного URL (глубина 0)");
  QVBoxLayout* scanLayout = new QVBoxLayout(scanBox);
  QHBoxLayout* settings = new QHBoxLayout;
  settings->addWidget(new QLabel("Тайм-аут, с:"));
  timeoutInput = new QSpinBox;
  timeoutInput->setRange(1, 60);
  timeoutInput->setValue(10);
  settings->addWidget(timeoutInput);
  settings->addStretch();
  scanLayout->addLayout(settings);
  permissionCheck = new QCheckBox("У меня есть разрешение на проверку выбранной цели");
  scanLayout->addWidget(permissionCheck);
  scanButton = new QPushButton("Начать проверку");
  scanLayout->addWidget(scanButton);
  layout->addWidget(scanBox);

  resultLabel = new QLabel("Результаты: проверка не выполнялась");
  resultLabel->setTextFormat(Qt::PlainText);
  resultLabel->setWordWrap(true);
  layout->addWidget(resultLabel);

  QTabWidget* tabs = new QTabWidget;
  findingTable = new QTableWidget(0, 3);
  findingTable->setHorizontalHeaderLabels({"Категория", "Признак", "Основание"});
  findingTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  findingTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  findingTable->verticalHeader()->hide();
  findingTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  findingTable->setWordWrap(true);
  tabs->addTab(findingTable, "Обнаруженные признаки");

  responseView = new QPlainTextEdit;
  responseView->setReadOnly(true);
  tabs->addTab(responseView, "HTTP-ответ");
  bodyView = new QPlainTextEdit;
  bodyView->setReadOnly(true);
  tabs->addTab(bodyView, "Тело ответа");
  layout->addWidget(tabs, 2);

  statusBar()->showMessage("Готов к работе | Без базы данных");

  connect(addButton, &QPushButton::clicked, this, &MainWindow::addTarget);
  connect(editButton, &QPushButton::clicked, this, &MainWindow::editTarget);
  connect(deleteButton, &QPushButton::clicked, this, &MainWindow::deleteTarget);
  connect(targetTable, &QTableWidget::itemSelectionChanged, this, &MainWindow::selectTarget);
  connect(scanButton, &QPushButton::clicked, this, &MainWindow::startScan);
  connect(&watcher, &QFutureWatcher<ScanResult>::finished, this, &MainWindow::finishScan);
}

int MainWindow::selectedRow() {
  int row = targetTable->currentRow();
  if (row < 0 || !targetTable->item(row, 0) || !targetTable->item(row, 0)->isSelected()) return -1;
  return row;
}

bool MainWindow::readTarget(Target& target) {
  QString name = nameInput->text().trimmed();
  QUrl url(urlInput->text().trimmed(), QUrl::StrictMode);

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
  targetTable->clearSelection();
  int count = targets.length();
  targetTable->setRowCount(count);

  for (int i = 0; i < count; i++) {
    const Target& target = targets.get(i);
    targetTable->setItem(i, 0, new QTableWidgetItem(QString::number(target.id)));
    targetTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(target.name)));
    targetTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(target.url)));
  }
}

void MainWindow::addTarget() {
  Target target;
  if (!readTarget(target)) return;

  target.id = nextId++;
  targets.pushBack(target);
  refreshTargets();
  targetTable->selectRow(targetTable->rowCount() - 1);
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
  targetTable->selectRow(row);
  permissionCheck->setChecked(false);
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
  nameInput->clear();
  urlInput->clear();
  permissionCheck->setChecked(false);
  statusBar()->showMessage("Цель удалена");
}

void MainWindow::selectTarget() {
  permissionCheck->setChecked(false);
  int row = selectedRow();
  if (row < 0 || row >= targetTable->rowCount()) return;

  nameInput->setText(QString::fromStdString(targets.get(row).name));
  urlInput->setText(QString::fromStdString(targets.get(row).url));
}

void MainWindow::setScanning(bool active) {
  scanning = active;
  targetTable->setEnabled(!active);
  nameInput->setEnabled(!active);
  urlInput->setEnabled(!active);
  addButton->setEnabled(!active);
  editButton->setEnabled(!active);
  deleteButton->setEnabled(!active);
  timeoutInput->setEnabled(!active);
  permissionCheck->setEnabled(!active);
  scanButton->setEnabled(!active);
}

void MainWindow::startScan() {
  if (scanning) return;
  int row = selectedRow();
  if (row < 0) {
    statusBar()->showMessage("Сначала выберите цель");
    return;
  }
  if (!permissionCheck->isChecked()) {
    statusBar()->showMessage("Подтвердите разрешение на проверку");
    return;
  }

  string url = targets.get(row).url;
  int timeout = timeoutInput->value();
  setScanning(true);
  permissionCheck->setChecked(false);
  findingTable->setRowCount(0);
  responseView->clear();
  bodyView->clear();
  resultLabel->setText("Проверяется: " + QString::fromStdString(url));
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
    resultLabel->setText("Ошибка: " + QString::fromUtf8(error.what()));
    statusBar()->showMessage("Проверка завершилась с ошибкой");
    return;
  } catch (...) {
    resultLabel->setText("Неизвестная ошибка проверки");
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
  resultLabel->setText(summary);

  QString headers = "URL: " + QString::fromStdString(response.url) + "\n";
  headers += "Протокол: " + QString::fromStdString(response.scheme) + "\n";
  headers += "HTTP-код: " + QString::number(response.statusCode) + "\n";
  headers += "Content-Type: " + QString::fromStdString(response.contentType) + "\n\n";
  for (size_t i = 0; i < response.headers.length(); i++) {
    const HttpHeader& header = response.headers.get(i);
    headers += QString::fromStdString(header.name + ": " + header.value) + "\n";
  }
  responseView->setPlainText(headers);
  QString body = QString::fromStdString(response.body);
  if (response.truncated) body += "\n[Тело усечено до 1 МиБ]";
  if (body.isEmpty()) body = "[Нет сохранённого текстового тела]";
  bodyView->setPlainText(body);

  findingTable->setRowCount(count);
  for (int i = 0; i < count; i++) {
    const Finding& finding = result.findings.get(i);
    findingTable->setItem(i, 0, new QTableWidgetItem(QString::fromStdString(finding.category)));
    findingTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(finding.title)));
    findingTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(finding.evidence)));
  }
  findingTable->resizeRowsToContents();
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
