#include "ReportExporter.h"

using namespace std;

string ReportExporter::escapeHtml(const string& text) const {
  string result;

  for (unsigned char ch : text) {
    if (ch == '&') result += "&amp;";
    else if (ch == '<') result += "&lt;";
    else if (ch == '>') result += "&gt;";
    else if (ch == '"') result += "&quot;";
    else if (ch == '\'') result += "&#39;";
    else if (ch < 32 || ch == 127) result += ' ';
    else result += ch;
  }

  return result;
}

string ReportExporter::displayUrl(const string& url) const {
  size_t end = url.find_first_of("?#");

  if (end == string::npos) return escapeHtml(url);

  return escapeHtml(url.substr(0, end)) + " [параметры скрыты]";
}

string ReportExporter::statusText(const ScanReport& report) const {
  if (!report.error.empty()) return "Ошибка";
  if (report.cancelled) return "Отменено";

  return "Завершено";
}

string ReportExporter::scanInfo(const ScanRecord& record, const ScanReport& report) const {
  int findings = 0, errors = 0;

  for (size_t i = 0; i < report.pages.length(); i++) {
    const ScanResult& page = report.pages.get(i);

    findings += page.findings.length();
    if (!page.response.error.empty()) errors++;
  }

  string html = "<h2>Сведения о проверке</h2>";
  html += "<p><b>Цель:</b> " + escapeHtml(record.target.name) + "</p>";
  html += "<p><b>Адрес:</b> " + displayUrl(record.target.url) + "</p>";
  html += "<p><b>Номер проверки:</b> ";

  if (record.id > 0) html += to_string(record.id);
  else html += "не сохранена в истории";

  html += "</p><p><b>Начало (UTC):</b> " + escapeHtml(record.startedAt) + "</p>";
  html += "<p><b>Окончание (UTC):</b> " + escapeHtml(record.finishedAt) + "</p>";
  html += "<p><b>Статус:</b> " + statusText(report) + "</p>";

  if (!report.error.empty()) html += "<p><b>Ошибка:</b> " + escapeHtml(report.error) + "</p>";

  const ScanSettings& settings = record.settings;

  html += "<h2>Параметры сканирования</h2>";
  html += "<p>Глубина: " + to_string(settings.depth) + "</p>";
  html += "<p>Тайм-аут: " + to_string(settings.timeout) + " с</p>";
  html += "<p>Лимит страниц: " + to_string(settings.maxPages) + "</p>";
  html += "<p>Задержка: " + to_string(settings.delay) + " мс</p>";
  html += string("<p>Активный анализ: ") + (settings.active ? "включен" : "выключен") + "</p>";

  html += "<h2>Сводка результатов</h2>";
  html += "<p>Обработано страниц: " + to_string(report.pages.length()) + "</p>";
  html += "<p>Ошибок HTTP-запросов: " + to_string(errors) + "</p>";
  html += "<p>Активных запросов: " + to_string(report.activeRequests) + "</p>";
  html += "<p>Обнаружено признаков: " + to_string(findings) + "</p>";

  return html;
}

string ReportExporter::pageInfo(const ScanResult& page) const {
  const HttpResponse& response = page.response;

  string html = "<h3>" + displayUrl(response.url) + "</h3>";
  html += "<p>HTTP-код: " + to_string(response.statusCode);
  html += " | Глубина: " + to_string(page.depth);
  html += " | Время запроса: " + to_string(response.requestTime) + " с</p>";

  if (!response.error.empty()) html += "<p>Ошибка: " + escapeHtml(response.error) + "</p>";
  if (response.truncated) html += "<p>Тело ответа усечено, анализ неполный.</p>";

  if (page.findings.isEmpty()) {
    if (!response.error.empty()) html += "<p>Анализ страницы не выполнен из-за ошибки запроса.</p>";
    else html += "<p>Признаки не обнаружены. Это не подтверждает безопасность страницы.</p>";

    return html;
  }

  for (size_t i = 0; i < page.findings.length(); i++) {
    const Finding& finding = page.findings.get(i);

    html += "<p><b>" + to_string(i + 1) + ". " + escapeHtml(finding.title) + "</b><br>";
    html += "Категория: " + escapeHtml(finding.category) + "<br>";
    html += "Метод: " + escapeHtml(finding.method) + "<br>";
    html += "Описание: " + escapeHtml(finding.evidence) + "</p>";
  }

  return html;
}

string ReportExporter::toHtml(const ScanRecord& record, const ScanReport& report) const {
  string html = "<!DOCTYPE html>\n<html lang=\"ru\"><head><meta charset=\"UTF-8\">\n";
  html += "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; style-src 'unsafe-inline'; base-uri 'none'; form-action 'none'\">\n";
  html += "<title>KEA — отчет о сканировании</title>\n";
  html += "<style>body {font-family: sans-serif; color: #222; max-width: 900px; margin: 32px auto; padding: 16px; overflow-wrap: anywhere;} "
          "h1, h2 {border-bottom: 1px solid #bbb; padding-bottom: 8px;} "
          "h3 {color: #333;} p {line-height: 1.4;}</style></head><body>\n";
  html += "<h1>KEA — отчет о сканировании</h1>";
  html += "<p>Конфиденциально. Отчет содержит сведения о проверяемом ресурсе.</p>";
  html += scanInfo(record, report);
  html += "<h2>Результаты по страницам</h2>";

  if (report.pages.isEmpty()) html += "<p>Нет обработанных страниц.</p>";

  for (size_t i = 0; i < report.pages.length(); i++) {
    html += pageInfo(report.pages.get(i));
  }

  html += "<h2>Ограничения</h2>";
  html += "<p>Результаты отражают обнаруженные признаки, а не подтвержденные уязвимости. "
          "Необходима ручная проверка. Отсутствие признаков не гарантирует безопасность. "
          "При отмене проверки или ошибках результаты могут быть неполными.</p>";
  html += "<p>Тела ответов и полные HTTP-заголовки не экспортируются. "
          "Параметры URL в адресах скрыты; описания признаков и ошибок могут содержать чувствительные сведения.</p>";
  html += "</body></html>\n";

  return html;
}
