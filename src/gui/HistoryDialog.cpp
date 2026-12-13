#include "HistoryDialog.h"

#include <QHeaderView>
#include <QMessageBox>

HistoryDialog::HistoryDialog(const Array<ScanRecord>& records, QWidget* parent)
  : QDialog(parent), records(records) {
  ui.setupUi(this);
  ui.historyTable->verticalHeader()->hide();
  ui.historyTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  ui.historyTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
  ui.historyTable->setRowCount(records.length());

  for (int i = 0; i < ui.historyTable->rowCount(); i++) {
    const ScanRecord& record = records.get(i);

    ui.historyTable->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
    ui.historyTable->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(record.target.name)));
    ui.historyTable->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(record.target.url)));
    ui.historyTable->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(record.startedAt)));
    ui.historyTable->setItem(i, 4, new QTableWidgetItem(statusText(record.status)));
    ui.historyTable->setItem(i, 5, new QTableWidgetItem(QString::number(record.pages)));
    ui.historyTable->setItem(i, 6, new QTableWidgetItem(QString::number(record.findings)));
    ui.historyTable->setItem(i, 7, new QTableWidgetItem(QString::number(record.activeRequests)));
  }

  connect(ui.openButton, &QPushButton::clicked, this, &HistoryDialog::openScan);
  connect(ui.compareButton, &QPushButton::clicked, this, &HistoryDialog::compareScans);
  connect(ui.closeButton, &QPushButton::clicked, this, &QDialog::reject);
}

QString HistoryDialog::statusText(const string& status) const {
  if (status == "completed") return "Завершено";
  if (status == "cancelled") return "Отменено";
  if (status == "failed") return "Ошибка";

  return "Неизвестно";
}

void HistoryDialog::openScan() {
  int row = -1;

  for (int i = 0; i < ui.historyTable->rowCount(); i++) {
    if (!ui.historyTable->item(i, 0)->isSelected()) continue;

    if (row != -1) {
      QMessageBox::information(this, "История", "Выберите одну проверку");
      return;
    }
    row = i;
  }

  if (row == -1) {
    QMessageBox::information(this, "История", "Выберите одну проверку");
    return;
  }

  selectedId = records.get(row).id;
  accept();
}

void HistoryDialog::compareScans() {
  int first = -1, second = -1;

  for (int i = 0; i < ui.historyTable->rowCount(); i++) {
    if (!ui.historyTable->item(i, 0)->isSelected()) continue;

    if (first == -1) first = i;
    else if (second == -1) second = i;
    else {
      QMessageBox::information(this, "История", "Выберите ровно две проверки");
      return;
    }
  }

  if (second == -1) {
    QMessageBox::information(this, "История", "Выберите две проверки с помощью Ctrl");
    return;
  }

  const ScanRecord& newer = records.get(first);
  const ScanRecord& older = records.get(second);

  if (older.target.url != newer.target.url) {
    QMessageBox::information(this, "Сравнение", "Выберите проверки одной цели с одинаковым URL");
    return;
  }

  QString result = QString::fromStdString(newer.target.url) + "\n\n";
  result += "Проверка № " + QString::number(second + 1) + " → № " + QString::number(first + 1) + "\n";
  result += "Статус: " + statusText(older.status) + " → " + statusText(newer.status) + "\n";
  result += "Страниц: " + QString::number(older.pages) + " → " + QString::number(newer.pages) + "\n";
  result += "Признаков: " + QString::number(older.findings) + " → " + QString::number(newer.findings) + "\n";
  result += "Активных запросов: " + QString::number(older.activeRequests) + " → " + QString::number(newer.activeRequests);

  const ScanSettings& a = older.settings;
  const ScanSettings& b = newer.settings;

  if (a.depth != b.depth || a.timeout != b.timeout || a.maxPages != b.maxPages || a.delay != b.delay || a.active != b.active) result += "\n\nНастройки проверок отличаются.";

  result += "\nСравнение количества признаков не подтверждает появление или устранение уязвимостей.";

  QMessageBox message(this);
  message.setWindowTitle("Сравнение проверок");
  message.setTextFormat(Qt::PlainText);
  message.setText(result);
  message.exec();
}

int HistoryDialog::getSelectedId() const {
  return selectedId;
}
