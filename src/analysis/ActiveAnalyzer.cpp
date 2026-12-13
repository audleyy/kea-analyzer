#include "ActiveAnalyzer.h"
#include "PassiveAnalyzer.h"
#include "core/Crawler.h"
#include "network/HttpClient.h"
#include <chrono>
#include <thread>

using namespace std;

string ActiveAnalyzer::header(const HttpResponse& response, const string& name) const {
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

bool ActiveAnalyzer::isLocal(const string& origin) const {
  return origin.rfind("http://127.0.0.1:", 0) == 0 || origin.rfind("https://127.0.0.1:", 0) == 0 || origin.rfind("http://[::1]:", 0) == 0 || origin.rfind("https://[::1]:", 0) == 0;
}

bool ActiveAnalyzer::isInputParameter(const string& name) const {
  return name == "q" || name == "search" || name == "query" || name == "id" ||
         name == "name" || name == "filter" || name == "term" || name == "keyword";
}

Array<ActiveAnalyzer::Parameter> ActiveAnalyzer::parameters(const string& url) const {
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

bool ActiveAnalyzer::probe(const string& url, const string& origin, const ScanSettings& settings, ScanProgress& progress, HttpResponse& response, bool cors) const {
  Crawler crawler;
  PageAddress address = crawler.resolve(url);

  if (address.url.empty() || address.origin != origin) return false;

  for (int waited = 0; waited < settings.delay && !progress.isCancelled(); waited += 25) {
    this_thread::sleep_for(chrono::milliseconds(25));
  }

  if (progress.isCancelled()) return false;

  HttpClient client;
  progress.addProbe();
  response = client.get(address.url, settings.timeout, &progress, cors);

  return response.error.empty() && !progress.isCancelled();
}

bool ActiveAnalyzer::isHtml(const HttpResponse& response) const {
  string type = response.contentType.substr(0, response.contentType.find(';'));

  for (char& ch : type) {
    if (ch >= 'A' && ch <= 'Z') ch -= 'A' - 'a';
  }

  size_t first = type.find_first_not_of(" \t");
  if (first == string::npos) return false;

  type = type.substr(first, type.find_last_not_of(" \t") - first + 1);

  return type == "text/html";
}

size_t ActiveAnalyzer::tagEnd(const string& html, size_t pos) const {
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

bool ActiveAnalyzer::containsMarkup(const string& html, const string& marker) const {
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

    if (tag == "script" || tag == "style" || tag == "textarea" || tag == "title" ||
        tag == "template" || tag == "noscript" || tag == "iframe" || tag == "xmp" ||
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

void ActiveAnalyzer::checkCors(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;
  HttpResponse response;

  if (baseline.statusCode >= 300 || !probe(baseline.url, origin, settings, progress, response, true)) return;

  if (response.statusCode < 200 || response.statusCode >= 300 ||
      header(response, "access-control-allow-origin") != "https://kea-check.invalid" ||
      header(baseline, "access-control-allow-origin") == "https://kea-check.invalid") return;

  if (header(response, "access-control-allow-credentials") == "true") {
    page.findings.pushBack({"CORS", "Тестовый Origin разрешен вместе с credentials",
      "Сервер разрешил тестовый Origin и указал Allow-Credentials: true. Требуется проверка чувствительности данных", "Активный"});
  } else {
    page.findings.pushBack({"CORS", "Тестовый Origin разрешен в ответе",
      "Сервер вернул Access-Control-Allow-Origin: https://kea-check.invalid. Возможна слишком широкая политика доступа.", "Активный"});
  }
}

void ActiveAnalyzer::checkSql(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;
  PassiveAnalyzer passive;

  if (baseline.statusCode >= 300 || baseline.truncated || !passive.databaseError(baseline).empty()) return;

  string url = baseline.url;
  size_t end = parameter.start + parameter.length;
  HttpResponse response;

  url.insert(end, "%27");

  if (!probe(url, origin, settings, progress, response) || response.truncated) return;

  string error = passive.databaseError(response);
  if (error.empty() || response.statusCode < 200 || response.statusCode >= 600 ||
      (response.statusCode >= 300 && response.statusCode < 400)) return;

  url = baseline.url;
  url.insert(end, "1");

  if (!probe(url, origin, settings, progress, response) || response.truncated ||
      response.statusCode < 200 || response.statusCode >= 300 || !passive.databaseError(response).empty()) return;

  page.findings.pushBack({"SQL-инъекция", "Признак ошибки SQL при изменении параметра",
    "Параметр " + parameter.name + ": ошибка " + error + " появилась только после добавления апострофа. Требуется ручное подтверждение.", "Активный"});
}

void ActiveAnalyzer::checkXss(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;

  if (baseline.statusCode >= 300 || baseline.truncated || !isHtml(baseline) ||
      baseline.body.find("kea-check-7f31") != string::npos ||
      containsMarkup(baseline.body, "<kea-check-7f31>")) return;

  string url = baseline.url;
  HttpResponse response;

  url.replace(parameter.start, parameter.length, "%3Ckea-check-7f31%3E");

  if (!probe(url, origin, settings, progress, response) || response.truncated ||
      response.statusCode < 200 || response.statusCode >= 300 || !isHtml(response)) return;

  if (containsMarkup(response.body, "<kea-check-7f31>")) {
    page.findings.pushBack({"XSS", "Неэкранированная HTML-разметка в ответе",
      "Параметр " + parameter.name + " отражается как HTML-тег. Возможна reflected XSS; выполнение JavaScript не проверялось.", "Активный"});
  }
}

void ActiveAnalyzer::checkRedirect(ScanResult& page, const Parameter& parameter, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const string& name = parameter.name;
  const HttpResponse& baseline = page.response;

  if (name != "next" && name != "url" && name != "redirect" && name != "return" &&
      name != "return_to" && name != "continue" && name != "destination") return;

  if (header(baseline, "location") == "https://kea-check.invalid/kea-redirect-check") return;

  string url = baseline.url;
  url.replace(parameter.start, parameter.length, "https%3A%2F%2Fkea-check.invalid%2Fkea-redirect-check");

  HttpResponse response;
  if (!probe(url, origin, settings, progress, response)) return;

  if ((response.statusCode == 301 || response.statusCode == 302 || response.statusCode == 303 ||
       response.statusCode == 307 || response.statusCode == 308) &&
      header(response, "location") == "https://kea-check.invalid/kea-redirect-check") {
    page.findings.pushBack({"Перенаправление", "Признак открытого перенаправления",
      "Параметр " + name + " управляет Location. Переход на проверочный домен не выполнялся.", "Активный"});
  }
}

void ActiveAnalyzer::analyze(ScanResult& page, const string& origin, const ScanSettings& settings, ScanProgress& progress) {
  const HttpResponse& baseline = page.response;
  if (!baseline.error.empty() || baseline.statusCode < 200 || baseline.statusCode >= 400) return;

  checkCors(page, origin, settings, progress);

  if (!isLocal(origin) || progress.isCancelled()) return;

  Array<Parameter> items = parameters(baseline.url);
  int checked = 0;

  for (size_t i = 0; i < items.length() && checked < 4 && !progress.isCancelled(); i++) {
    const Parameter& parameter = items.get(i);

    if (!isInputParameter(parameter.name)) continue;

    checkSql(page, parameter, origin, settings, progress);
    checkXss(page, parameter, origin, settings, progress);
    checked++;
  }

  if (items.length() == 1 && !progress.isCancelled()) {
    checkRedirect(page, items.get(0), origin, settings, progress);
  }
}
