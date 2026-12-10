#ifndef CRAWLER_H
#define CRAWLER_H

#include <curl/curl.h>
#include "models/HttpResponse.h"

using namespace std;

struct PageAddress {
  string url;
  string origin;
  bool hasQuery = false;
};

class Crawler {
private:
  string lower(string text) const;
  string trim(const string& text) const;
  bool isSpace(char ch) const;

  bool isValidLink(const string& link, const string& base) const;
  CURLUcode readUrlPart(CURLU* handle, CURLUPart part, string& value, unsigned int flags = 0) const;
  PageAddress readAddress(CURLU* handle) const;
  bool isAllowed(const PageAddress& address, const string& origin) const;

  bool isTagBoundary(char ch) const;
  bool isIgnoredTag(const string& tag) const;
  size_t tagEnd(const string& html, size_t start) const;
  size_t skipTagContent(const string& html, const string& normalized, const string& tag, size_t pos) const;

  string readAttributeValue(const string& html, size_t& pos, size_t end) const;
  bool readHref(const string& html, size_t start, size_t end, string& href) const;
  Array<string> readLinks(const string& html, string& base, bool& hasBase) const;

  bool isRedirect(long statusCode) const;
  bool isHtml(const HttpResponse& response) const;
  Array<string> readRedirect(const HttpResponse& response, const string& origin) const;

public:
  PageAddress resolve(const string& link, const string& base = "") const;
  Array<string> links(const HttpResponse& response, const string& origin) const;
};

#endif
