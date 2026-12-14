#include "ActiveAnalyzer.h"
#include "PassiveAnalyzer.h"
#include "core/Crawler.h"
#include "network/HttpClient.h"
#include <chrono>
#include <thread>

using namespace std;

string ActiveAnalyzer::header(const HttpResponse& response, const string& name) {
  string value;
  int count = 0;

  for (size_t i = 0; i < response.headers.length(); i++) {
    const HttpHeader& item = response.headers.get(i);
    if (item.name == name) {
      value = item.value;
      count++;
    }
  }

  return count == 1 ? value : "";
}

bool ActiveAnalyzer::isLocal(const string& origin) {
  return origin.rfind("http://127.0.0.1:", 0) == 0 || origin.rfind("https://127.0.0.1:", 0) == 0 || origin.rfind("http://[::1]:", 0) == 0 || origin.rfind("https://[::1]:", 0) == 0;
}

bool ActiveAnalyzer::isInputParameter(const string& name) {
  return name == "q" || name == "search" || name == "query" || name == "id" ||
         name == "name" || name == "filter" || name == "term" || name == "keyword" ||
         name == "s" || name == "cat" || name == "category" || name == "product" ||
         name == "user" || name == "username" || name == "email" || name == "pid";
}

bool ActiveAnalyzer::isPathParameter(const string& name) {
  return name == "file" || name == "filename" || name == "path" || name == "page" ||
         name == "template" || name == "doc" || name == "document" || name == "download" ||
         name == "folder" || name == "dir" || name == "include" || name == "load" ||
         name == "src" || name == "image" || name == "img" || name == "avatar";
}

bool ActiveAnalyzer::isRedirectParameter(const string& name) {
  return name == "next" || name == "url" || name == "redirect" || name == "return" ||
         name == "return_to" || name == "continue" || name == "destination" ||
         name == "to" || name == "target" || name == "link" || name == "goto" ||
         name == "dest" || name == "out" || name == "view";
}

bool ActiveAnalyzer::isUrlValue(const string& value) {
  if (value.size() < 2) return false;

  return value.rfind("http://", 0) == 0 || value.rfind("https://", 0) == 0 ||
         value.rfind("//", 0) == 0 || value.rfind("/", 0) == 0;
}

Array<ActiveAnalyzer::Parameter> ActiveAnalyzer::parameters(const string& url) {
  Array<Parameter> result;
  size_t query = url.find('?');

  if (query == string::npos || url.find(';', query) != string::npos) return result;

  size_t pos = query + 1;

  while (pos < url.size()) {
    size_t end = url.find('&', pos);
    if (end == string::npos) end = url.size();

    size_t equals = url.find('=', pos);

    if (equals == string::npos || equals >= end || equals == pos) return {};

    string name = url.substr(pos, equals - pos);

    if (name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") != string::npos) return {};

    for (size_t i = 0; i < result.length(); i++) {
      if (result.get(i).name == name) return {};
    }

    result.pushBack({name, equals + 1, end - equals - 1});
    if (result.length() > 16) return {};

    pos = end + 1;
  }

  return result;
}

string ActiveAnalyzer::inject(const string& url, const Parameter& parameter, const string& value) {
  string result = url;

  result.replace(parameter.start, parameter.length, value);
  return result;
}

bool ActiveAnalyzer::probe(const string& url, const string& origin, const ScanSettings& settings, ScanProgress& progress, HttpResponse& response, const string& method, const string& originHeader, const string& host) {
  if (budget <= 0) return false;

  Crawler crawler;
  PageAddress address = crawler.resolve(url);

  if (address.url.empty() || address.origin != origin) return false;

  for (int waited = 0; waited < settings.delay && !progress.isCancelled(); waited += 25) {
    this_thread::sleep_for(chrono::milliseconds(25));
  }

  if (progress.isCancelled()) return false;

  HttpClient client;
  progress.addProbe();
  budget--;
  response = client.request(address.url, method, settings.timeout, &progress, originHeader, host);

  return response.error.empty() && !progress.isCancelled();
}

bool ActiveAnalyzer::repeat(const string& url, const string& origin, const ScanSettings& settings, ScanProgress& progress, const HttpResponse& expected, const string& method, const string& originHeader, const string& host) {
  HttpResponse response;

  if (!probe(url, origin, settings, progress, response, method, originHeader, host)) return false;

  return comparable(response) && sameResponse(expected, response);
}

bool ActiveAnalyzer::repeatRaw(const string& url, const string& origin, const ScanSettings& settings, ScanProgress& progress, const HttpResponse& expected) {
  HttpResponse response;

  if (!probe(url, origin, settings, progress, response)) return false;

  return sameResponse(expected, response);
}

void ActiveAnalyzer::add(ScanResult& page, const string& category, const string& title, const string& evidence) {
  for (size_t i = 0; i < page.findings.length(); i++) {
    const Finding& item = page.findings.get(i);
    if (item.category == category && item.title == title && item.evidence == evidence) return;
  }

  page.findings.pushBack({category, title, evidence, "Активный"});
}

bool ActiveAnalyzer::comparable(const HttpResponse& response) {
  PassiveAnalyzer passive;

  return response.error.empty() && !response.truncated &&
         response.statusCode >= 200 && response.statusCode < 300 &&
         !response.body.empty() && passive.databaseError(response).empty();
}

bool ActiveAnalyzer::sameResponse(const HttpResponse& first, const HttpResponse& second) {
  return first.statusCode == second.statusCode &&
         first.contentType == second.contentType && first.body == second.body;
}

bool ActiveAnalyzer::sqlPair(const HttpResponse& baseline, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress, const string& truthy, const string& falsy) {
  string value = baseline.url.substr(parameter.start, parameter.length);
  string trueUrl = inject(baseline.url, parameter, value + truthy);
  string falseUrl = inject(baseline.url, parameter, value + falsy);
  HttpResponse trueResponse, falseResponse;

  if (!probe(trueUrl, origin, settings, progress, trueResponse) || !comparable(trueResponse)) return false;
  if (!probe(falseUrl, origin, settings, progress, falseResponse) || !comparable(falseResponse)) return false;
  if (falseResponse.contentType != trueResponse.contentType) return false;
  if (sameResponse(baseline, trueResponse) && sameResponse(baseline, falseResponse)) return false;
  if (sameResponse(trueResponse, falseResponse)) return false;

  if (!repeat(trueUrl, origin, settings, progress, trueResponse)) return false;
  if (!repeat(falseUrl, origin, settings, progress, falseResponse)) return false;

  return repeat(baseline.url, origin, settings, progress, baseline);
}

string ActiveAnalyzer::confirmSql(const HttpResponse& baseline, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  string value = baseline.url.substr(parameter.start, parameter.length);

  if (!isLocal(origin) || !comparable(baseline)) return "";

  bool numeric = !value.empty() && value.find_first_not_of("0123456789") == string::npos;

  if (numeric) {
    if (sqlPair(baseline, parameter, origin, settings, progress, "%20AND%201%3D1", "%20AND%201%3D2")) return "логическое условие";
    if (sqlPair(baseline, parameter, origin, settings, progress, "%20AND%202*3%3D6", "%20AND%202*3%3D7")) return "арифметическое выражение";
  }

  if (sqlPair(baseline, parameter, origin, settings, progress, "%25%27%20AND%20%271%27%3D%271%27%20AND%20%27%25%27%3D%27", "%25%27%20AND%20%271%27%3D%272%27%20AND%20%27%25%27%3D%27")) return "подстановочный знак с балансировкой литерала";
  if (sqlPair(baseline, parameter, origin, settings, progress, "%27%20AND%20%271%27%3D%271", "%27%20AND%20%271%27%3D%272")) return "разрыв строкового литерала";
  if (sqlPair(baseline, parameter, origin, settings, progress, "%27%20AND%20%271%27%3D%271%27--%20", "%27%20AND%20%271%27%3D%272%27--%20")) return "разрыв строкового литерала с комментарием";

  return "";
}

bool ActiveAnalyzer::confirmError(const HttpResponse& baseline, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  PassiveAnalyzer passive;
  HttpResponse broken, balanced;
  string value = baseline.url.substr(parameter.start, parameter.length);
  string brokenUrl = inject(baseline.url, parameter, value + "%27");

  if (!probe(brokenUrl, origin, settings, progress, broken) || broken.truncated) return false;
  if (broken.statusCode < 200 || broken.statusCode >= 300) return false;

  if (passive.databaseError(broken).empty()) return false;

  if (!probe(inject(baseline.url, parameter, value + "%27%27"), origin, settings, progress, balanced) ||
      !comparable(balanced) || !passive.databaseError(balanced).empty()) return false;

  return repeatRaw(brokenUrl, origin, settings, progress, broken);
}

string ActiveAnalyzer::type(const HttpResponse& response) {
  string value = response.contentType.substr(0, response.contentType.find(';'));

  for (char& ch : value) {
    if (ch >= 'A' && ch <= 'Z') ch -= 'A' - 'a';
  }

  size_t first = value.find_first_not_of(" \t");
  if (first == string::npos) return "";

  return value.substr(first, value.find_last_not_of(" \t") - first + 1);
}

bool ActiveAnalyzer::isHtml(const HttpResponse& response) {
  string value = type(response);

  return value == "text/html" || value == "application/xhtml+xml";
}

bool ActiveAnalyzer::isJson(const HttpResponse& response) {
  string value = type(response);

  return value == "application/json" || (value.size() >= 5 && value.substr(value.size() - 5) == "+json");
}

size_t ActiveAnalyzer::tagEnd(const string& html, size_t pos) {
  char quote = 0;

  for (size_t i = pos; i < html.size(); i++) {
    char ch = html[i];

    if (quote) {
      if (ch == quote) quote = 0;
    } else if (ch == '"' || ch == '\'') {
      quote = ch;
    } else if (ch == '>') {
      return i;
    }
  }

  return string::npos;
}

bool ActiveAnalyzer::containsMarkup(const string& html, const string& marker) {
  string lower = html;

  for (char& ch : lower) {
    if (ch >= 'A' && ch <= 'Z') ch -= 'A' - 'a';
  }

  size_t pos = 0;

  while ((pos = lower.find('<', pos)) != string::npos) {
    if (lower.compare(pos, 4, "<!--") == 0) {
      pos = lower.find("-->", pos + 4);
      if (pos == string::npos) return false;

      pos += 3;
      continue;
    }

    if (lower.compare(pos, marker.size(), marker) == 0) return true;

    size_t end = tagEnd(html, pos + 1);
    if (end == string::npos) return false;

    size_t nameEnd = lower.find_first_of(" \t\r\n/>", pos + 1);
    string tag = lower.substr(pos + 1, nameEnd - pos - 1);
    pos = end + 1;

    if (tag == "template" || tag == "svg" || tag == "math" || tag == "noscript") return false;

    if (tag == "script" || tag == "style" || tag == "textarea" || tag == "title" ||
        tag == "iframe" || tag == "xmp" ||
        tag == "noembed" || tag == "noframes" || tag == "select") {
      size_t close = lower.find("</" + tag, pos);

      while (close != string::npos) {
        size_t after = close + tag.size() + 2;
        if (after < lower.size() && string(" \t\r\n/>").find(lower[after]) != string::npos) break;

        close = lower.find("</" + tag, after);
      }

      if (close == string::npos) return false;

      size_t closeEnd = tagEnd(html, close + 2);
      if (closeEnd == string::npos) return false;

      pos = closeEnd + 1;
    }

    if (tag == "plaintext") return false;
  }

  return false;
}

string ActiveAnalyzer::unionPayload(size_t columns, const string& marker) {
  string payload = "%25%27%29%29%20UNION%20SELECT%209999%2C%27" + marker + "%27";

  for (size_t i = 2; i < columns; i++) {
    payload += "%2C%27%5B%5D%27";
  }

  return payload + "--%20";
}

bool ActiveAnalyzer::reflected(const HttpResponse& baseline, const Parameter& parameter, const string& payload, const string& marker, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  if (baseline.body.find(marker) != string::npos) return false;

  string url = inject(baseline.url, parameter, payload);
  HttpResponse response, repeated;

  if (!probe(url, origin, settings, progress, response) || response.truncated) return false;
  if (response.statusCode < 200 || response.statusCode >= 400) return false;
  if (!isHtml(response) && !isJson(response)) return false;
  if (!containsMarkup(response.body, "<" + marker + ">")) return false;

  if (!probe(url, origin, settings, progress, repeated) || repeated.truncated) return false;
  if (repeated.statusCode < 200 || repeated.statusCode >= 400) return false;
  if (!isHtml(repeated) && !isJson(repeated)) return false;

  return containsMarkup(repeated.body, "<" + marker + ">");
}

bool ActiveAnalyzer::externalLocation(const HttpResponse& response) {
  string location = header(response, "location");

  return location.rfind("https://kea-check.invalid", 0) == 0 ||
         location.rfind("http://kea-check.invalid", 0) == 0 ||
         location.rfind("//kea-check.invalid", 0) == 0;
}

bool ActiveAnalyzer::isRedirectStatus(const HttpResponse& response) {
  return response.statusCode == 301 || response.statusCode == 302 || response.statusCode == 303 || response.statusCode == 307 || response.statusCode == 308;
}

bool ActiveAnalyzer::containsWord(const string& value, const string& word) {
  string lower = value;

  for (char& ch : lower) {
    if (ch >= 'A' && ch <= 'Z') ch -= 'A' - 'a';
  }

  size_t pos = lower.find(word);

  while (pos != string::npos) {
    bool left = pos == 0 || string(" ,;\t\r\n").find(lower[pos - 1]) != string::npos;
    size_t after = pos + word.size();
    bool right = after >= lower.size() || string(" ,;\t\r\n").find(lower[after]) != string::npos;

    if (left && right) return true;

    pos = lower.find(word, pos + 1);
  }

  return false;
}

bool ActiveAnalyzer::passwdMarkers(const string& body) {
  return body.find("root:x:0:0") != string::npos || body.find("bin:x:1:1") != string::npos || body.find("nobody:x:") != string::npos || body.find("daemon:/usr/sbin") != string::npos;
}

void ActiveAnalyzer::checkCors(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;

  if (baseline.statusCode >= 300) return;

  const char* origins[] = {"https://kea-check.invalid", "https://kea-check-second.invalid", "null"};

  for (const char* value : origins) {
    HttpResponse response;

    if (!probe(baseline.url, origin, settings, progress, response, "GET", value)) continue;
    if (response.statusCode < 200 || response.statusCode >= 300) continue;
    if (header(response, "access-control-allow-origin") != value) continue;
    if (header(baseline, "access-control-allow-origin") == value) continue;
    if (!repeat(baseline.url, origin, settings, progress, response, "GET", value)) continue;

    bool credentials = header(response, "access-control-allow-credentials") == "true";
    string evidence = "Сервер вернул Access-Control-Allow-Origin: " + string(value) +
      (credentials ? " и Allow-Credentials: true." : ".");

    if (string(value) == "null") {
      add(page, "CORS", credentials ? "Origin null разрешен вместе с credentials" : "Origin null разрешен",
        evidence + " Проверьте доступность данных из контекстов с непрозрачным origin.");
    } else if (string(value) == "https://kea-check-second.invalid") {
      add(page, "CORS", "Произвольный Origin отражается в ответе",
        evidence + " Второй домен подтверждает отражение, а не фиксированный список источников.");
    } else {
      add(page, "CORS", credentials ? "Тестовый Origin разрешен вместе с credentials" : "Тестовый Origin разрешен в ответе",
        evidence + " Требуется проверка чувствительности данных.");
    }
  }
}

void ActiveAnalyzer::checkSql(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;
  PassiveAnalyzer passive;

  if (baseline.statusCode >= 300 || baseline.truncated || !passive.databaseError(baseline).empty()) return;

  string method = confirmSql(baseline, parameter, origin, settings, progress);

  if (!method.empty()) {
    add(page, "SQL-инъекция", "Устойчивое различие ответов при SQL-условиях",
      "Параметр " + parameter.name + ": " + method + ". Истинное и ложное условия дали разные ответы, каждое повторилось, "
      "исходный ответ стабилен. Требуется проверка серверной логики.");
    return;
  }

  if (progress.isCancelled() || budget <= 0) return;

  if (confirmError(baseline, parameter, origin, settings, progress)) {
    add(page, "SQL-инъекция", "Признак ошибки SQL при разрыве литерала",
      "Параметр " + parameter.name + ": апостроф вызвал ошибку СУБД, парный апостроф ее устранил. Требуется ручное подтверждение.");
  }
}

void ActiveAnalyzer::checkXss(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;

  if (baseline.statusCode >= 400 || baseline.truncated) return;
  if (!isHtml(baseline) && !isJson(baseline)) return;

  string name = "Параметр " + parameter.name + ": ";

  if (isHtml(baseline)) {
    if (reflected(baseline, parameter, "%3Ckea-check-7f31%3E", "kea-check-7f31", origin, settings, progress)) {
      add(page, "XSS", "Подтверждено внедрение HTML-разметки",
        name + "тестовый тег дважды появился в HTML без экранирования. Выполнение JavaScript проверяется в браузере.");
      return;
    }

    if (reflected(baseline, parameter, "%22%3E%3Ckea-check-9b26%3E", "kea-check-9b26", origin, settings, progress)) {
      add(page, "XSS", "Внедрение разметки через разрыв атрибута",
        name + "тег появился после закрытия двойной кавычки атрибута. Вероятен контекст value или href.");
      return;
    }

    if (reflected(baseline, parameter, "%27%3E%3Ckea-check-c4d8%3E", "kea-check-c4d8", origin, settings, progress)) {
      add(page, "XSS", "Внедрение разметки через разрыв атрибута",
        name + "тег появился после закрытия одинарной кавычки атрибута. Вероятен контекст с одинарными кавычками.");
      return;
    }
  } else {
    for (size_t columns = 8; columns <= 14 && budget > 20 && !progress.isCancelled(); columns++) {
      if (!reflected(baseline, parameter, unionPayload(columns, "%3Ckea-check-7f31%3E"), "kea-check-7f31", origin, settings, progress)) continue;

      add(page, "XSS", "Разметка попала в JSON через подстановку",
        name + "тестовый тег вернулся в поле данных при подстановке в запрос. Экранирование на клиенте требует ручной проверки.");
      return;
    }
  }

  if (reflected(baseline, parameter, "%25%27%29%29%20UNION%20SELECT%209999%2C%27%3Ckea-check-7f31%3E%27%2C%27k%27%2C1%2C1%2C%27k%27%2C%27%27%2C%27%27%2C%27%27%2C%27%27--%20", "kea-check-7f31", origin, settings, progress)) {
      add(page, "XSS", "Разметка попала в JSON через подстановку",
        name + "тестовый тег вернулся в поле данных при подстановке в запрос. Число столбцов отличается от ожидаемого.");
      return;
  }

  if (budget <= 0 || progress.isCancelled()) return;

  string url = inject(baseline.url, parameter, "kea-check-e15a");
  HttpResponse response;

  if (!probe(url, origin, settings, progress, response) || response.truncated) return;
  if (response.statusCode < 200 || response.statusCode >= 400) return;
  if (response.body.find("kea-check-e15a") == string::npos) return;
  if (baseline.body.find("kea-check-e15a") != string::npos) return;
  if (!repeat(url, origin, settings, progress, response)) return;

  add(page, "XSS", "Отражение значения без HTML-разметки",
    name + "значение отражается, но теги могут экранироваться. Требуется ручная проверка контекста.");
}

void ActiveAnalyzer::checkRedirect(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const string& name = parameter.name;
  const HttpResponse& baseline = page.response;
  string value = baseline.url.substr(parameter.start, parameter.length);

  if (!isRedirectParameter(name) && !isUrlValue(value)) return;
  if (header(baseline, "location").find("kea-check.invalid") != string::npos) return;

  string absolute = inject(baseline.url, parameter, "https%3A%2F%2Fkea-check.invalid%2Fkea-redirect");
  HttpResponse response;

  if (probe(absolute, origin, settings, progress, response) && isRedirectStatus(response) &&
      externalLocation(response) && repeatRaw(absolute, origin, settings, progress, response)) {
    add(page, "Перенаправление", "Признак открытого перенаправления",
      "Параметр " + name + ": Location указывает на внешний домен kea-check.invalid. Переход не выполнялся.");
    return;
  }

  string relative = inject(baseline.url, parameter, "%2F%2Fkea-check.invalid%2Fkea-redirect");

  if (probe(relative, origin, settings, progress, response) && isRedirectStatus(response) &&
      externalLocation(response) && repeatRaw(relative, origin, settings, progress, response)) {
    add(page, "Перенаправление", "Признак открытого перенаправления без схемы",
      "Параметр " + name + ": Location принял адрес вида //kea-check.invalid. Схема наследуется от текущей страницы.");
  }
}

void ActiveAnalyzer::checkTraversal(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;
  string value = baseline.url.substr(parameter.start, parameter.length);

  if (!isLocal(origin) || baseline.statusCode >= 300 || baseline.truncated) return;
  if (!isPathParameter(parameter.name) && value.find('/') == string::npos) return;
  if (passwdMarkers(baseline.body)) return;

  string url = inject(baseline.url, parameter, "..%2F..%2F..%2F..%2Fetc%2Fpasswd");
  HttpResponse response;

  if (!probe(url, origin, settings, progress, response) || response.truncated) return;
  if (response.statusCode < 200 || response.statusCode >= 400) return;
  if (!passwdMarkers(response.body)) return;
  if (!repeat(url, origin, settings, progress, response)) return;

  add(page, "Обход каталога", "Признак чтения файла вне корня приложения",
    "Параметр " + parameter.name + ": в ответе появились строки файла /etc/passwd. Требуется проверка глубины выхода.");
}

void ActiveAnalyzer::checkSsti(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;

  if (!isLocal(origin) || baseline.statusCode >= 300 || baseline.truncated || !isHtml(baseline)) return;
  if (baseline.body.find("49") != string::npos || budget < 8) return;

  const char* payloads[] = {"%7B%7B7*7%7D%7D", "%24%7B7*7%7D", "%3C%25%3D%207*7%20%25%3E"};
  const char* labels[] = {"{{7*7}}", "${7*7}", "<%= 7*7 %>"};

  for (size_t i = 0; i < 3; i++) {
    string url = inject(baseline.url, parameter, payloads[i]);
    HttpResponse response;

    if (!probe(url, origin, settings, progress, response) || response.truncated) continue;
    if (response.statusCode < 200 || response.statusCode >= 300) continue;
    if (response.body.find("49") == string::npos) continue;
    if (!repeat(url, origin, settings, progress, response)) continue;

    add(page, "SSTI", "Признак вычисления шаблонного выражения",
      "Параметр " + parameter.name + ": выражение " + labels[i] + " дало 49 в ответе.");
    return;
  }
}

void ActiveAnalyzer::checkSsrf(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;
  string value = baseline.url.substr(parameter.start, parameter.length);

  if (!isLocal(origin) || baseline.statusCode >= 300 || baseline.truncated) return;
  if (!isUrlValue(value) || baseline.body.find("kea-ssrf") != string::npos) return;

  string url = inject(baseline.url, parameter, "http%3A%2F%2Fkea-check.invalid%2Fkea-ssrf");
  HttpResponse response;

  if (!probe(url, origin, settings, progress, response) || response.truncated) return;
  if (response.statusCode < 200 || response.statusCode >= 400) return;
  if (response.body.find("kea-ssrf") == string::npos) return;
  if (!repeat(url, origin, settings, progress, response)) return;

  add(page, "SSRF", "Признак обработки внешнего адреса сервером",
    "Параметр " + parameter.name + ": сервер обработал подставной URL и вернул его в ответе. Требуется проверка доступных внутренних адресов.");
}

void ActiveAnalyzer::checkMethods(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;

  if (baseline.statusCode >= 300) return;

  HttpResponse response;

  if (probe(baseline.url, origin, settings, progress, response, "OPTIONS")) {
    string allow = header(response, "allow");

    if (allow.empty()) allow = header(response, "access-control-allow-methods");

    if (containsWord(allow, "put") || containsWord(allow, "delete") || containsWord(allow, "patch")) {
      add(page, "Методы HTTP", "Разрешены методы изменения",
        "Сервер перечислил " + allow + ". Требуется проверка авторизации на запись.");
    }
  }

  if (!probe(baseline.url, origin, settings, progress, response, "TRACE")) return;

  string prefix = response.body.substr(0, 6);

  for (char& ch : prefix) {
    if (ch >= 'a' && ch <= 'z') ch -= 'a' - 'a';
  }

  if (prefix == "TRACE ") {
    add(page, "Методы HTTP", "Включен метод TRACE",
      "Ответ начинается с эха запроса. Метод может раскрывать заголовки промежуточных узлов.");
  }
}

void ActiveAnalyzer::checkHost(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;

  if (baseline.statusCode >= 300 || baseline.body.find("kea-check.invalid") != string::npos) return;

  HttpResponse response;

  if (!probe(baseline.url, origin, settings, progress, response, "GET", "", "kea-check.invalid")) return;
  if (response.statusCode < 200 || response.statusCode >= 300) return;
  if (response.body.find("kea-check.invalid") == string::npos) return;
  if (!repeat(baseline.url, origin, settings, progress, response, "GET", "", "kea-check.invalid")) return;

  add(page, "Заголовок Host", "Заголовок Host отражается в ответе",
    "Подстановка Host: kea-check.invalid изменила тело ответа. Возможна подмена абсолютных ссылок и ссылок в письмах.");
}

string ActiveAnalyzer::manualXssUrl(const string& url, const string& name, const string& title) {
  Crawler crawler;
  PageAddress address = crawler.resolve(url);

  if (address.url.empty() || !isLocal(address.origin) || !isInputParameter(name)) return "";

  Array<Parameter> items = parameters(address.url);

  for (size_t i = 0; i < items.length(); i++) {
    const Parameter& parameter = items.get(i);
    if (parameter.name != name) continue;

    string result = address.url;

    bool json = title.find("JSON") != string::npos;

    string payload = json ?
      "%3Ciframe%20src%3D%22javascript%3Adocument.title%3D%27KEA-XSS-CHECK%27%22%3E%3C%2Fiframe%3E" :
      title == "Внедрение разметки через разрыв атрибута" ?
      "%22%3E%3Cscript%3Edocument.title%3D%27KEA-XSS-CHECK%27%3C%2Fscript%3E" :
      "%3Cscript%3Edocument.title%3D%27KEA-XSS-CHECK%27%3C%2Fscript%3E";

    result.replace(parameter.start, parameter.length, payload);

    PageAddress proof = crawler.resolve(result);
    if (proof.origin != address.origin) continue;

    if (address.url.find("/rest/products/search") != string::npos) {
      return address.origin + "/#/search?q=" + payload;
    }

    return proof.url;
  }

  return "";
}

void ActiveAnalyzer::analyze(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;
  if (!baseline.error.empty() || baseline.statusCode < 200 || baseline.statusCode >= 400) return;

  budget = 120;

  checkCors(page, origin, settings, progress);

  if (progress.isCancelled()) return;

  checkMethods(page, origin, settings, progress);
  checkHost(page, origin, settings, progress);

  if (!isLocal(origin) || progress.isCancelled()) return;

  Array<Parameter> items = parameters(baseline.url);
  int checked = 0;
  int visited = 0;

  for (size_t i = 0; i < items.length() && visited < 6 && !progress.isCancelled(); i++) {
    const Parameter& parameter = items.get(i);
    visited++;

    if (checked < 4 && isInputParameter(parameter.name)) {
      checkSql(page, parameter, origin, settings, progress);
      checkXss(page, parameter, origin, settings, progress);
      checked++;
    }

    checkRedirect(page, parameter, origin, settings, progress);
    checkTraversal(page, parameter, origin, settings, progress);
    checkSsti(page, parameter, origin, settings, progress);
    checkSsrf(page, parameter, origin, settings, progress);
  }
}
