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

  return findings;
}
