#include "UnlockDialog.h"

UnlockDialog::UnlockDialog(Storage& storage)
  : storage(storage),
    creating(!storage.hasPassphrase()) {
  ui.setupUi(this);

  ui.confirmEdit->setVisible(creating);

  if (creating) {
    ui.titleLabel->setText("Настройка хранилища");
    ui.descriptionLabel->setText("Создайте мастер-пароль");
    ui.submitButton->setText("Создать");
  }
  else {
    ui.titleLabel->setText("Хранилище заблокировано");
    ui.descriptionLabel->setText("Введите мастер-пароль");
    ui.submitButton->setText("Разблокировать");
  }

  connect(
    ui.submitButton,
    &QPushButton::clicked,
    this,
    &UnlockDialog::submit
  );

  connect(
    ui.cancelButton,
    &QPushButton::clicked,
    this,
    &QDialog::reject
  );

  ui.passwordEdit->setFocus();

  adjustSize();
}

void UnlockDialog::submit() {
  QString password = ui.passwordEdit->text();

  if (password.isEmpty()) {
    QMessageBox::warning(this, "Ошибка", "Введите пароль");
    return;
  }

  if (creating) {
    if (password.size() < 16) {
      QMessageBox::warning(this, "Ошибка", "Пароль должен содержать не менее 16 символов");

      return;
    }

    if (password != ui.confirmEdit->text()) {
      QMessageBox::warning(this, "Ошибка", "Пароли не совпадают");
      return;
    }
  }

  ui.passwordEdit->clear();
  ui.confirmEdit->clear();

  try {
    if (creating && !storage.createPassphrase(password.toStdString())) {
      QMessageBox::warning(this, "Ошибка", "Не удалось создать мастер-пароль");
      reject();
      return;
    }

    if (storage.unlock(password.toStdString())) {
      accept();
      return;
    }

    QMessageBox::warning(this, "Ошибка", "Не удалось разблокировать хранилище");

    if (creating) reject();
    else ui.passwordEdit->setFocus();

  } catch (const SqlError& error) {
    QMessageBox::critical(this, "Ошибка PostgreSQL", "SQLSTATE: " + QString::fromStdString(error.getState()));

    if (creating) reject();
  } catch (const exception&) {
    QMessageBox::critical(this, "Ошибка", "Не удалось выполнить операцию с хранилищем");

    if (creating) reject();
  }
}
