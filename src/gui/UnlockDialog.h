#ifndef UNLOCKDIALOG_H
#define UNLOCKDIALOG_H

#include <QDialog>
#include <QMessageBox>

#include "ui_UnlockDialog.h"
#include "storage/Storage.h"

class UnlockDialog : public QDialog {
private:
  Ui::UnlockDialog ui;
  Storage& storage;
  bool creating;

  void submit();

public:
  explicit UnlockDialog(Storage& storage);
};

#endif