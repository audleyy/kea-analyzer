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
  return origin.rfind("http://127.0.0.1:", 0) == 0 || origin.rfind("https://127.0.0.1:", 0) == 0 ||
    origin.rfind("http://[::1]:", 0) == 0 || origin.rfind("https://[::1]:", 0) == 0;
}

bool ActiveAnalyzer::checkParameter(const string& url, string& name, string& value, string& prefix) const {
  size_t query = url.find('?');
  if (query == string::npos) return false;

  string parameter = url.substr(query + 1);
  if (parameter.find_first_of("&;") != string::npos) return false;

  size_t equals = parameter.find('=');
  if (equals == string::npos || equals == 0) return false;

  name = parameter.substr(0, equals);
  value = parameter.substr(equals + 1);
  prefix = url.substr(0, query + equals + 2);

  return true;
}

bool ActiveAnalyzer::probe(const string& url, const string& origin, const ScanSettings& settings,
                          ScanProgress& progress, HttpResponse& response, bool cors) const {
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

void ActiveAnalyzer::analyze(ScanResult& page, const string& origin, const ScanSettings& settings,
                             ScanProgress& progress) {
  const HttpResponse& baseline = page.response;
  if (!baseline.error.empty() || baseline.statusCode < 200 || baseline.statusCode >= 400) return;

  HttpResponse response;

  // Контролируемый запрос к тому же URL с другим Origin.
  if (baseline.statusCode < 300 && probe(baseline.url, origin, settings, progress, response, true)) {
    if (response.statusCode >= 200 && response.statusCode < 300 &&
        header(response, "access-control-allow-origin") == "https://kea-check.invalid" &&
        header(baseline, "access-control-allow-origin") != "https://kea-check.invalid") {
      string credentials = header(response, "access-control-allow-credentials");
      if (credentials == "true") {
        page.findings.pushBack({"CORS", "Тестовый Origin разрешен вместе с credentials",
          "Сервер разрешил тестовый Origin и указал Allow-Credentials: true. Требуется проверка чувствительности данных.", "Активный"});
      } else {
        page.findings.pushBack({"CORS", "Тестовый Origin разрешен в ответе",
          "Сервер вернул Access-Control-Allow-Origin: https://kea-check.invalid. Возможна слишком широкая политика доступа.", "Активный"});
      }
    }
  }

  // Изменяем параметры только у явно заданного локального URL.
  if (!isLocal(origin) || progress.isCancelled()) return;

  string name;
  string value;
  string prefix;
  if (!checkParameter(baseline.url, name, value, prefix)) return;

  if (name == "q" || name == "search" || name == "query" || name == "id" ||
      name == "name" || name == "filter" || name == "term" || name == "keyword") {
    if (baseline.statusCode < 300 &&
        baseline.body.find("KeaInputCheck7f31") == string::npos &&
        probe(prefix + "KeaInputCheck7f31", origin, settings, progress, response) &&
        response.statusCode >= 200 && response.statusCode < 300 &&
        response.body.find("KeaInputCheck7f31") != string::npos) {
      page.findings.pushBack({"Ввод данных", "Отражение тестовой строки в ответе",
        "Параметр " + name + " отражается в ответе. Это не подтверждает XSS; требуется проверка контекста вывода.", "Активный"});
    }

    PassiveAnalyzer passive;
    if (baseline.statusCode < 300 && passive.databaseError(baseline).empty() && !baseline.truncated &&
        probe(prefix + value + "%27", origin, settings, progress, response)) {
      string error = passive.databaseError(response);

      if (!error.empty()) {
        page.findings.pushBack({"Ввод данных", "Признак ошибки SQL при изменении параметра",
          "Параметр " + name + ": после добавления апострофа появился маркер " + error +
          ". Это не подтверждает SQL-инъекцию.", "Активный"});
      }
    }
  }

  if (name == "next" || name == "url" || name == "redirect" || name == "return" ||
      name == "return_to" || name == "continue" || name == "destination") {
    if (header(baseline, "location") == "https://kea-check.invalid/kea-redirect-check") return;

    if (probe(prefix + "https%3A%2F%2Fkea-check.invalid%2Fkea-redirect-check", origin, settings, progress, response) &&
        (response.statusCode == 301 || response.statusCode == 302 || response.statusCode == 303 ||
         response.statusCode == 307 || response.statusCode == 308) &&
        header(response, "location") == "https://kea-check.invalid/kea-redirect-check") {
      page.findings.pushBack({"Перенаправление", "Признак открытого перенаправления",
        "Параметр " + name + " управляет Location. Переход на проверочный домен не выполнялся.", "Активный"});
    }
  }
}
