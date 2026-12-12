#ifndef REPORTFILE_H
#define REPORTFILE_H

#include <QString>
#include <string>

using namespace std;

class ReportFile {
public:
  void save(const QString& path, const string& html) const;
};

#endif
