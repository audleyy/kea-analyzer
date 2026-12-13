#include "ScanEngine.h"
#include "Crawler.h"
#include "network/HttpClient.h"
#include "analysis/PassiveAnalyzer.h"
#include "analysis/ActiveAnalyzer.h"
#include "queue.h"
#include <chrono>
#include <thread>

using namespace std;

struct ScanTask {
  string url;
  int depth = 0;
};

ScanReport ScanEngine::scan(const string& url, const ScanSettings& settings, ScanProgress& progress) {
  ScanReport report;
  progress.resetCounts();

  if (settings.depth < 0 || settings.depth > 5 || settings.timeout < 1 || settings.timeout > 60 || settings.maxPages < 1 || settings.maxPages > 50 || settings.delay < 250 || settings.delay > 5000) {
    report.error = "Некорректные параметры сканирования";
    return report;
  }

  Crawler crawler;
  PageAddress root = crawler.resolve(url);

  if (root.url.empty()) {
    report.error = "Некорректный адрес цели";
    return report;
  }

  size_t maxPages = settings.maxPages;
  Queue<ScanTask> pending;
  Array<string> visited;
  HttpClient client;
  PassiveAnalyzer analyzer;
  ActiveAnalyzer activeAnalyzer;

  pending.push({root.url, 0});
  visited.pushBack(root.url);
  progress.addScheduled();

  while (!pending.isEmpty() && !progress.isCancelled()) {
    ScanTask task = pending.front();
    pending.pop();

    ScanResult page;
    page.depth = task.depth;
    page.response = client.get(task.url, settings.timeout, &progress);

    if (progress.isCancelled() && page.response.error == "Запрос отменен") break;

    page.findings = analyzer.analyze(page.response);

    if (settings.active && task.depth == 0 && !progress.isCancelled()) {
      activeAnalyzer.analyze(page, root.origin, settings, progress);
    }

    report.pages.pushBack(page);
    progress.addCompleted();

    if (task.depth == 0 && !page.response.error.empty()) {
      if (!progress.isCancelled()) report.error = "Не удалось получить ответ от исходной страницы";
      break;
    }

    if (task.depth < settings.depth && !progress.isCancelled() &&
        visited.length() < maxPages) {
      Array<string> links = crawler.links(page.response, root.origin);

      for (size_t i = 0; i < links.length() && visited.length() < maxPages &&
           !progress.isCancelled(); i++) {
        const string& link = links.get(i);
        bool exists = false;

        for (size_t j = 0; j < visited.length(); j++) {
          if (visited.get(j) == link) {
            exists = true;
            break;
          }
        }

        if (!exists) {
          visited.pushBack(link);
          pending.push({link, task.depth + 1});
          progress.addScheduled();
        }
      }
    }

    if (!pending.isEmpty()) {
      for (int waited = 0; waited < settings.delay && !progress.isCancelled(); waited += 25) {
        this_thread::sleep_for(chrono::milliseconds(25));
      }
    }
  }

  int completed, scheduled;
  progress.getCounts(completed, scheduled, report.activeRequests);
  report.cancelled = progress.isCancelled();
  return report;
}
