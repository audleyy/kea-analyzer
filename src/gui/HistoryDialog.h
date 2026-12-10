#ifndef HISTORYDIALOG_H
#define HISTORYDIALOG_H

#include <QDialog>
#include "ui_HistoryDialog.h"
#include "array.h"
#include "models/ScanRecord.h"

using namespace std;

class HistoryDialog : public QDialog {
private:
  Ui::HistoryDialog ui;
  Array<ScanRecord> records;
  int selectedId = 0;

  QString statusText(const string& status) const;
  void openScan();
  void compareScans();

public:
  explicit HistoryDialog(const Array<ScanRecord>& records, QWidget* parent = nullptr);
  int getSelectedId() const;
};

#endif
