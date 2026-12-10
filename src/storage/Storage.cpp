#include "Storage.h"
#include <string.h>

Storage::Storage(const string& connectionInfo) {
  connection = PQconnectdb(connectionInfo.c_str());
}

Storage::~Storage() {
  lock();

  if (connection != nullptr) {
    PQfinish(connection);
  }
}

bool Storage::isConnected() const {
  return connection != nullptr && PQstatus(connection) == CONNECTION_OK;
}

string Storage::getError() const {
  return PQerrorMessage(connection);
}

string Storage::readQuery(const string& fileName) const {
  QFile file(QString::fromStdString(":/sql/" + fileName));

  if (!file.open(QIODevice::ReadOnly)) {
    throw runtime_error("Не удалось открыть SQL-файл");
  }

  string query = file.readAll().toStdString();

  if (file.error() != QFileDevice::NoError || query.empty()) {
    throw runtime_error("Не удалось прочитать SQL-файл");
  }

  return query;
}

PGresult* Storage::executeQuery(const string& fileName, int count, const char* const* params) const {
  if (!isConnected()) {
    throw runtime_error("Нет соединения с PostgreSQL");
  }

  string query = readQuery(fileName);

  PGresult* result = PQexecParams(connection, query.c_str(), count, nullptr, params, nullptr, nullptr, 0);

  if (result == nullptr) {
    throw runtime_error("Не получен результат SQL-запроса: " + fileName);
  }

  if (PQresultStatus(result) != PGRES_TUPLES_OK && PQresultStatus(result) != PGRES_COMMAND_OK) {
    char* code = PQresultErrorField(result, PG_DIAG_SQLSTATE);

    string sqlState = code != nullptr ? string(code) : "unknown";

    PQclear(result);

    throw SqlError("Ошибка выполнения SQL-запроса: " + fileName +
    " (SQLSTATE: " + sqlState + ")", sqlState);
  }

  return result;
}

bool Storage::hasPassphrase() const {
  PGresult* result = executeQuery("hasPassphrase.sql");

  bool exists = PQntuples(result) > 0;

  PQclear(result);

  return exists;
}

bool Storage::createPassphrase(const string& password) {
  if (password.empty() || password.find('\0') != string::npos) {
    return false;
  }

  const char* params[] = {password.c_str()};

  PGresult* result = executeQuery("createPassphrase.sql", 1, params);

  bool success = PQntuples(result) == 1;

  PQclear(result);

  return success;
}

bool Storage::verifyPassphrase(const string& password) const {
  if (password.empty() || password.find('\0') != string::npos) {
    return false;
  }

  const char* params[] = {password.c_str()};

  try {
    PGresult* result = executeQuery("verifyPassphrase.sql", 1, params);

    bool success = PQntuples(result) == 1 && strcmp(PQgetvalue(result, 0, 0), "t") == 0;

    PQclear(result);

    return success;
  } catch (const SqlError& error) {
    if (error.getState() == "39000") {
      return false;
    }

    throw;
  }
}

void Storage::lock() {
  explicit_bzero(sessionKey, sizeof(sessionKey));
}

bool Storage::isUnlocked() const {
  return sessionKey[0] != '\0';
}

bool Storage::unlock(const string& password) {
  lock();

  if (!verifyPassphrase(password)) return false;

  const char* params[] = {password.c_str()};

  PGresult* result = executeQuery("createStorageKey.sql", 1, params);
  PQclear(result);

  result = executeQuery("loadStorageKey.sql", 1, params);

  if (PQntuples(result) != 1 || PQgetisnull(result, 0, 0) || PQgetlength(result, 0, 0) != 64) {
    PQclear(result);
    throw runtime_error("Не удалось получить ключ хранилища");
  }

  const char* key = PQgetvalue(result, 0, 0);

  for (int i = 0; i < 64; i++) {
    if (!((key[i] >= '0' && key[i] <= '9') || (key[i] >= 'a' && key[i] <= 'f'))) {
      PQclear(result);
      throw runtime_error("Некорректный ключ хранилища");
    }
  }

  memcpy(sessionKey, key, 64);
  sessionKey[64] = '\0';

  PQclear(result);
  return true;
}

void Storage::checkUnlocked() const {
  if (!isUnlocked()) {
    throw runtime_error("Хранилище заблокировано");
  }
}

void Storage::checkTarget(const Target& target) const {
  if (target.name.empty() || target.url.empty() ||
      target.name.find('\0') != string::npos || target.url.find('\0') != string::npos) {
    throw runtime_error("Некорректные данные цели");
  }
}

int Storage::addTarget(const Target& target) {
  checkUnlocked();
  checkTarget(target);

  const char* params[] = {target.name.c_str(), target.url.c_str(), sessionKey};
  PGresult* result = executeQuery("addTarget.sql", 3, params);

  int id;
  try {
    if (PQntuples(result) != 1 || PQgetisnull(result, 0, 0)) {
      throw runtime_error("Не удалось добавить цель");
    }

    id = stoi(PQgetvalue(result, 0, 0));
  } catch (...) {
    PQclear(result);
    throw;
  }

  PQclear(result);
  return id;
}

Array<Target> Storage::loadTargets() const {
  checkUnlocked();

  const char* params[] = {sessionKey};
  PGresult* result = executeQuery("loadTargets.sql", 1, params);

  Array<Target> targets;

  try {
    for (int i = 0; i < PQntuples(result); i++) {
      Target target;
      target.id = stoi(PQgetvalue(result, i, 0));
      target.name = PQgetvalue(result, i, 1);
      target.url = PQgetvalue(result, i, 2);

      targets.pushBack(target);
    }
  } catch (...) {
    PQclear(result);
    throw;
  }

  PQclear(result);
  return targets;
}

void Storage::updateTarget(const Target& target) {
  checkUnlocked();
  checkTarget(target);

  if (target.id <= 0) throw runtime_error("Некорректный идентификатор цели");

  string id = to_string(target.id);
  const char* params[] = {id.c_str(), target.name.c_str(), target.url.c_str(), sessionKey};

  PGresult* result = executeQuery("updateTarget.sql", 4, params);

  bool success = PQntuples(result) == 1;
  PQclear(result);

  if (!success) throw runtime_error("Цель не найдена");
}

void Storage::deleteTarget(int id) {
  checkUnlocked();

  if (id <= 0) throw runtime_error("Некорректный идентификатор цели");

  string targetId = to_string(id);
  const char* params[] = {targetId.c_str()};

  PGresult* result = executeQuery("deleteTarget.sql", 1, params);

  bool success = PQntuples(result) == 1;
  PQclear(result);

  if (!success) throw runtime_error("Цель не найдена");
}
