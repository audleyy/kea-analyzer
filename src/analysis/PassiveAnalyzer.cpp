#include "PassiveAnalyzer.h"
#include <sstream>

using namespace std;

string PassiveAnalyzer::lower(string text) {
  for (char& elem : text) {
    if (elem >= 'A' && elem <= 'Z') {
      elem = elem - ('A' - 'a');
    }
  }
  return text;
}

string PassiveAnalyzer::trim(const string& text) {
  size_t first = text.find_first_not_of(" \t\r\n");

  if (first == string::npos) return "";

  size_t last = text.find_last_not_of(" \t\r\n");

  return text.substr(first, last - first + 1);
}

bool PassiveAnalyzer::hasDirective(const string& value, const string& name) {
  istringstream parts(value);
  string part;

  while (getline(parts, part, ';')) {
    istringstream words(part);

    string directive;
    string argument;

    words >> directive >> argument;

    if (lower(directive) == name && !argument.empty()) return true;
  }
  return false;
}

void PassiveAnalyzer::checkCookie(const string& value, bool https, Array<Finding>& findings) {
  istringstream parts(value);
  string part;

  getline(parts, part, ';');

  size_t equals = part.find('=');

  if (equals == string::npos) return;

  string cookieName = trim(part.substr(0, equals));
  bool secure = false;
  bool httpOnly = false;
  string sameSite;

  while (getline(parts, part, ';')) {
    size_t pos = part.find('=');
    string attribute = lower(trim(part.substr(0, pos)));

    if (attribute == "secure" && pos == string::npos) secure = true;

    if (attribute == "httponly" && pos == string::npos) httpOnly = true;

    if (attribute == "samesite" && pos != string::npos) {
      sameSite = lower(trim(part.substr(pos + 1)));
    }
  }

  string evidence = "Cookie: " + cookieName + ". Назначение требует уточнения";

  if (https && !secure) findings.pushBack({"Cookie", "Нет Secure", evidence});

  if (!httpOnly) findings.pushBack({"Cookie", "Нет HttpOnly", evidence});

  if (sameSite != "lax" && sameSite != "strict" && sameSite != "none") {
    findings.pushBack({"Cookie", "Нет корректного SameSite", evidence});
  }

  if (sameSite == "none" && !secure) {
    findings.pushBack({"Cookie", "SameSite=None без Secure", evidence});
  }
}

string PassiveAnalyzer::databaseError(const HttpResponse& response) {
  string body = lower(response.body);
  const char* patterns[] = {
    "you have an error in your sql syntax",
    "sqlstate[",
    "pg::syntaxerror",
    "syntax error at or near",
    "psycopg2.errors.syntaxerror",
    "sqlite3.operationalerror",
    "unclosed quotation mark after the character string",
    "unterminated quoted string",
    "ora-00933",
    "ora-01756"
  };

  for (const char* pattern : patterns) {
    if (body.find(pattern) != string::npos) return pattern;
  }

  return "";
}

Array<Finding> PassiveAnalyzer::analyze(const HttpResponse& response) {
  Array<Finding> findings;

  if (response.tlsError) {
    findings.pushBack({"TLS", "Ошибка проверки сертификата", response.error});
  }
  if (!response.error.empty()) return findings;

  bool https = lower(response.scheme) == "https";
  string type = lower(trim(response.contentType.substr(0, response.contentType.find(';'))));
  bool html = type == "text/html" || type == "application/xhtml+xml";
  bool hasCsp = false;
  bool hasNoSniff = false;
  bool hasFrameProtection = false;
  bool hasHsts = false;
  bool hasReferrerPolicy = false;
  string allowOrigin;
  bool allowCredentials = false;

  for (size_t i = 0; i < response.headers.length(); i++) {
    const HttpHeader& header = response.headers.get(i);
    string name = lower(header.name);
    string value = trim(header.value);
    string normalized = lower(value);

    if (name == "content-security-policy" && !value.empty()) {
      hasCsp = true;

      if (hasDirective(value, "frame-ancestors")) hasFrameProtection = true;
    }

    if (name == "x-content-type-options" && normalized == "nosniff") {
      hasNoSniff = true;
    }

    if (name == "x-frame-options" && (normalized == "deny" || normalized == "sameorigin")) {
      hasFrameProtection = true;
    }

    if (name == "strict-transport-security") {
      istringstream parts(normalized);
      string part;

      while (getline(parts, part, ';')) {
        size_t pos = part.find('=');

        if (pos == string::npos || trim(part.substr(0, pos)) != "max-age") continue;

        string number = trim(part.substr(pos + 1));

        if (number.empty() || number.find_first_not_of("0123456789") != string::npos) continue;

        if (number.find_first_not_of('0') != string::npos) hasHsts = true;
      }
    }

    if (name == "server" && !value.empty()) {
      findings.pushBack({"Раскрытие информации", "Заголовок Server", value});
    }

    if (name == "x-powered-by" && !value.empty()) {
      findings.pushBack({"Раскрытие информации", "Заголовок X-Powered-By", value});
    }

    if (name == "referrer-policy" && !value.empty()) {
      hasReferrerPolicy = true;
      if (normalized == "unsafe-url") {
        findings.pushBack({"Заголовки", "Referrer-Policy: unsafe-url", "Полный URL может передаваться другим сайтам."});
      }
    }

    if (name == "access-control-allow-origin") allowOrigin = value;
    if (name == "access-control-allow-credentials" && normalized == "true") allowCredentials = true;

    if ((name == "x-aspnet-version" || name == "x-generator") && !value.empty()) {
      findings.pushBack({"Раскрытие информации", "Служебный заголовок " + name, value});
    }

    if (name == "set-cookie") checkCookie(value, https, findings);
  }

  if (!https && lower(response.scheme) == "http") {
    findings.pushBack({"Транспорт", "Незашифрованный HTTP", "Ответ получен по HTTP."});
  }

  if (html && !hasCsp) {
    findings.pushBack({"Заголовки", "Нет CSP", "В HTML-ответе нет непустого Content-Security-Policy."});
  }

  if (!hasNoSniff) {
    findings.pushBack({"Заголовки", "Нет X-Content-Type-Options: nosniff", "Заголовок отсутствует или отличается от nosniff."});
  }

  if (html && !hasFrameProtection) {
    findings.pushBack({"Заголовки", "Не найдена защита от встраивания", "Нет X-Frame-Options DENY/SAMEORIGIN или CSP frame-ancestors с аргументом."});
  }
  
  if (https && !hasHsts) {
    findings.pushBack({"Заголовки", "Нет действующего HSTS", "Не найден Strict-Transport-Security с положительным max-age."});
  }

  if (html && !hasReferrerPolicy) {
    findings.pushBack({"Заголовки", "Нет явной Referrer-Policy", "Рекомендация по настройке: браузер может применять собственную политику по умолчанию."});
  }

  if (allowOrigin == "*") {
    findings.pushBack({"CORS", "Разрешен любой Origin", "Допустимо для общедоступных данных; конфигурацию следует проверить."});
    if (allowCredentials) {
      findings.pushBack({"CORS", "Wildcard вместе с credentials", "Браузеры не разрешают credentialed CORS при ACAO: *."});
    }
  }

  if (allowOrigin == "null" && allowCredentials) {
    findings.pushBack({"CORS", "Origin null вместе с credentials", "Следует проверить допустимость доступа из контекстов с непрозрачным origin."});
  }

  string error = databaseError(response);
  if (!error.empty()) {
    findings.pushBack({"Раскрытие информации", "Признак ошибки базы данных в ответе", "Совпадение с шаблоном: " + error});
  }

  string path = response.url.substr(0, response.url.find('?'));
  string body = lower(response.body);

  if (response.statusCode >= 200 && response.statusCode < 300) {
    if (path.size() >= 5 && path.substr(path.size() - 5) == "/.env" &&
        (body.find("db_password=") != string::npos || body.find("api_key=") != string::npos)) {
      findings.pushBack({"Раскрытие информации", "Признак доступности файла .env", "Ответ содержит характерные имена переменных окружения; значения не выводятся в основание."});
    }

    if (path.size() >= 12 && path.substr(path.size() - 12) == "/.git/config" &&
        body.find("[core]") != string::npos && body.find("repositoryformatversion") != string::npos) {
      findings.pushBack({"Раскрытие информации", "Признак доступности настроек Git", "Ответ содержит характерные поля конфигурации Git."});
    }
  }

  if (html) {
    if (body.find("<title>index of ") != string::npos && body.find("parent directory") != string::npos) {
      findings.pushBack({"Раскрытие информации", "Признаки листинга каталога", "Найдены характерные элементы страницы Index of."});
    }

    if (body.find("traceback (most recent call last)") != string::npos ||
        body.find("stack trace:") != string::npos) {
      findings.pushBack({"Раскрытие информации", "Признак трассировки исключения", "Ответ содержит характерный маркер трассировки."});
    }
  }

  return findings;
}
