#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QFutureWatcher>
#include "array.h"
#include "models/Target.h"
#include "models/ScanResult.h"

using namespace std;

class QLineEdit;
class QTableWidget;
class QPlainTextEdit;
class QCheckBox;
class QSpinBox;
class QPushButton;
class QLabel;
class QCloseEvent;

class MainWindow : public QMainWindow {
private:
  Array<Target> targets;
  int nextId = 1;
  QLineEdit* nameInput;
  QLineEdit* urlInput;
  QTableWidget* targetTable;
  QTableWidget* findingTable;
  QPlainTextEdit* responseView;
  QPlainTextEdit* bodyView;
  QCheckBox* permissionCheck;
  QSpinBox* timeoutInput;
  QPushButton* addButton;
  QPushButton* editButton;
  QPushButton* deleteButton;
  QPushButton* scanButton;
  QLabel* resultLabel;
  QFutureWatcher<ScanResult> watcher;
  bool scanning = false;

  void refreshTargets();
  bool readTarget(Target& target);
  int selectedRow();
  void addTarget();
  void editTarget();
  void deleteTarget();
  void selectTarget();
  void startScan();
  void finishScan();
  void setScanning(bool active);
  void closeEvent(QCloseEvent* event) override;

public:
  MainWindow();
};

#endif
