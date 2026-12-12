#include "ReportFile.h"

#include <QByteArray>
#include <QSaveFile>
#include <QFileInfo>
#include <QPdfWriter>
#include <QPageSize>
#include <QTextDocument>
#include <stdexcept>

using namespace std;

void ReportFile::save(const QString& path, const string& html) const {
  QString suffix = QFileInfo(path).suffix().toLower();

  if (suffix != "html" && suffix != "pdf") {
    throw runtime_error("Укажите расширение файла .html или .pdf");
  }

  QSaveFile file(path);
  file.setDirectWriteFallback(false);

  if (!file.open(QIODevice::WriteOnly)) throw runtime_error("Не удалось открыть файл отчета");

  if (!file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
    throw runtime_error("Не удалось ограничить права доступа к отчету");
  }

  if (suffix == "html") {
    QByteArray data = QByteArray::fromStdString(html);

    if (file.write(data) != data.size()) throw runtime_error("Не удалось записать отчет");
  } else {
    QTextDocument document;
    document.setHtml(QString::fromStdString(html));

    QPdfWriter writer(&file);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setTitle("KEA — отчет о сканировании");
    document.print(&writer);
  }

  if (file.pos() <= 0) throw runtime_error("Сформирован пустой отчет");

  if (!file.commit()) throw runtime_error("Не удалось сохранить отчет");
}
