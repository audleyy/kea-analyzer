#include "Crawler.h"

using namespace std;

string Crawler::lower(string text) const {
  for (char& ch : text) {
    if (ch >= 'A' && ch <= 'Z') {
      ch = ch - ('A' - 'a');
    }
  }

  return text;
}

string Crawler::trim(const string& text) const {
  size_t first = text.find_first_not_of(" \t\r\n\f");

  if (first == string::npos) return "";

  size_t last = text.find_last_not_of(" \t\r\n\f");

  return text.substr(first, last - first + 1);
}

bool Crawler::isSpace(char ch) const {
  return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == '\f';
}

bool Crawler::isValidLink(const string& link, const string& base) const {
  if (link.empty() || link.size() > 4096 || link[0] == '#') return false;

  for (unsigned char ch : link) {
    if (ch <= 32 || ch == 127 || ch == '\\') return false;
  }

  if (!base.empty()) return true;

  string value = lower(link);

  return value.rfind("http://", 0) == 0 || value.rfind("https://", 0) == 0;
}

CURLUcode Crawler::readUrlPart(CURLU* handle, CURLUPart part, string& value, unsigned int flags) const {
  char* data = nullptr;
  CURLUcode result = curl_url_get(handle, part, &data, flags);

  try {
    if (result == CURLUE_OK) {
      value = data;
    }
  } catch (...) {
    curl_free(data);
    throw;
  }

  curl_free(data);

  return result;
}

PageAddress Crawler::readAddress(CURLU* handle) const {
  string scheme, host, port;

  if (readUrlPart(handle, CURLUPART_SCHEME, scheme) != CURLUE_OK) return {};
  if (readUrlPart(handle, CURLUPART_HOST, host) != CURLUE_OK) return {};
  if (readUrlPart(handle, CURLUPART_PORT, port, CURLU_DEFAULT_PORT) != CURLUE_OK) return {};

  string zone;

  if (readUrlPart(handle, CURLUPART_ZONEID, zone) != CURLUE_NO_ZONEID) return {};

  scheme = lower(scheme);
  host = lower(host);

  if ((scheme != "http" && scheme != "https") || host.empty()) return {};

  if (curl_url_set(handle, CURLUPART_FRAGMENT, nullptr, 0) != CURLUE_OK) return {};
  if (curl_url_set(handle, CURLUPART_HOST, host.c_str(), 0) != CURLUE_OK) return {};

  PageAddress address;

  if (readUrlPart(handle, CURLUPART_URL, address.url, CURLU_NO_DEFAULT_PORT) != CURLUE_OK) return {};

  address.origin = scheme + "://" + host + ":" + port;

  string query;
  address.hasQuery = readUrlPart(handle, CURLUPART_QUERY, query, CURLU_GET_EMPTY) == CURLUE_OK;

  return address;
}

PageAddress Crawler::resolve(const string& link, const string& base) const {
  string value = trim(link);
  PageAddress address;

  if (!isValidLink(value, base)) return address;

  CURLU* handle = curl_url();

  if (handle == nullptr) return address;

  try {
    bool valid = true;

    if (!base.empty()) {
      valid = curl_url_set(handle, CURLUPART_URL, base.c_str(), CURLU_DISALLOW_USER) == CURLUE_OK;
    }

    if (valid) {
      valid = curl_url_set(handle, CURLUPART_URL, value.c_str(), CURLU_DISALLOW_USER) == CURLUE_OK;
    }

    if (valid) {
      address = readAddress(handle);
    }
  } catch (...) {
    curl_url_cleanup(handle);
    throw;
  }

  curl_url_cleanup(handle);

  return address;
}

bool Crawler::isAllowed(const PageAddress& address, const string& origin) const {
  return !address.url.empty() && address.origin == origin && !address.hasQuery;
}

bool Crawler::isTagBoundary(char ch) const {
  return isSpace(ch) || ch == '/' || ch == '>';
}

bool Crawler::isIgnoredTag(const string& tag) const {
  const char* tags[] = {
    "script", "style", "textarea", "title",
    "template", "noscript", "iframe", "xmp", "noembed", "noframes", "select"
  };

  for (const char* name : tags) {
    if (tag == name) return true;
  }

  return false;
}

size_t Crawler::tagEnd(const string& html, size_t start) const {
  char quote = '\0';

  for (size_t i = start; i < html.size(); i++) {
    char ch = html[i];

    if (quote != '\0') {
      if (ch == quote) quote = '\0';
    } else if (ch == '"' || ch == '\'') {
      quote = ch;
    } else if (ch == '>') {
      return i;
    }
  }

  return string::npos;
}

size_t Crawler::skipTagContent(const string& html, const string& normalized, const string& tag, size_t pos) const {
  string closingTag = "</" + tag;
  size_t close = normalized.find(closingTag, pos);

  while (close != string::npos) {
    size_t after = close + closingTag.size();

    if (after < html.size() && isTagBoundary(html[after])) {
      size_t end = tagEnd(html, close + 2);

      if (end == string::npos) return string::npos;

      return end + 1;
    }

    close = normalized.find(closingTag, after);
  }

  return string::npos;
}

string Crawler::readAttributeValue(const string& html, size_t& pos, size_t end) const {
  char quote = html[pos];

  if (quote == '"' || quote == '\'') {
    size_t first = ++pos;

    while (pos < end && html[pos] != quote) pos++;

    string value = html.substr(first, pos - first);

    if (pos < end) pos++;

    return value;
  }

  size_t first = pos;

  while (pos < end && !isSpace(html[pos])) pos++;

  return html.substr(first, pos - first);
}

bool Crawler::readHref(const string& html, size_t start, size_t end, string& href) const {
  size_t pos = start;

  while (pos < end) {
    while (pos < end && (isSpace(html[pos]) || html[pos] == '/')) pos++;

    if (pos == end) break;

    size_t first = pos;

    while (pos < end && !isSpace(html[pos]) && html[pos] != '=' && html[pos] != '/') pos++;

    if (pos == first) {
      pos++;
      continue;
    }

    string name = lower(html.substr(first, pos - first));

    while (pos < end && isSpace(html[pos])) pos++;

    if (pos == end || html[pos] != '=') {
      if (name == "href") return true;
      continue;
    }

    pos++;

    while (pos < end && isSpace(html[pos])) pos++;

    if (pos == end) return name == "href";

    string value = readAttributeValue(html, pos, end);

    if (name == "href") {
      href = value;
      return true;
    }
  }

  return false;
}

Array<string> Crawler::readLinks(const string& html, string& base, bool& hasBase) const {
  Array<string> found;
  string normalized = lower(html);
  size_t pos = 0;

  while ((pos = html.find('<', pos)) != string::npos) {
    if (normalized.compare(pos, 4, "<!--") == 0) {
      size_t end = html.find("-->", pos + 4);

      if (end == string::npos) break;

      pos = end + 3;
      continue;
    }

    size_t first = pos + 1;
    size_t nameEnd = first;

    while (nameEnd < html.size() && !isTagBoundary(html[nameEnd])) nameEnd++;

    string tag = normalized.substr(first, nameEnd - first);
    size_t end = tagEnd(html, nameEnd);

    if (end == string::npos) break;

    pos = end + 1;

    if (isIgnoredTag(tag)) {
      pos = skipTagContent(html, normalized, tag, pos);

      if (pos == string::npos) break;

      continue;
    }

    if (tag == "plaintext") break;

    if (tag == "base" && !hasBase) {
      hasBase = readHref(html, nameEnd, end, base);
      continue;
    }

    if (tag != "a" && tag != "area") continue;
    if (found.length() >= 1000) continue;

    string href;

    if (readHref(html, nameEnd, end, href) && !href.empty() && href.size() <= 4096) {
      found.pushBack(href);
    }
  }

  return found;
}

bool Crawler::isRedirect(long statusCode) const {
  switch (statusCode) {
    case 301:
    case 302:
    case 303:
    case 307:
    case 308:
      return true;

    default:
      return false;
  }
}

bool Crawler::isHtml(const HttpResponse& response) const {
  if (response.statusCode < 200 || response.statusCode >= 300) return false;

  string type = response.contentType.substr(0, response.contentType.find(';'));
  type = lower(trim(type));

  return type == "text/html" || type == "application/xhtml+xml";
}

Array<string> Crawler::readRedirect(const HttpResponse& response, const string& origin) const {
  Array<string> found;
  string location;
  int count = 0;

  for (size_t i = 0; i < response.headers.length(); i++) {
    const HttpHeader& header = response.headers.get(i);

    if (header.name == "location") {
      location = header.value;
      count++;
    }
  }

  if (count != 1) return found;

  PageAddress address = resolve(location, response.url);

  if (isAllowed(address, origin)) {
    found.pushBack(address.url);
  }

  return found;
}

Array<string> Crawler::links(const HttpResponse& response, const string& origin) const {
  Array<string> found;

  if (!response.error.empty() || response.truncated) return found;

  if (isRedirect(response.statusCode)) {
    return readRedirect(response, origin);
  }

  if (!isHtml(response)) return found;

  string base;
  bool hasBase = false;
  Array<string> hrefs = readLinks(response.body, base, hasBase);
  string baseUrl = response.url;

  if (hasBase && !trim(base).empty()) {
    if (base.find('&') != string::npos) return found;

    PageAddress address = resolve(base, response.url);

    if (address.origin != origin || address.url.empty()) return found;

    baseUrl = address.url;
  }

  for (size_t i = 0; i < hrefs.length(); i++) {
    const string& href = hrefs.get(i);

    if (href.find('&') != string::npos) continue;

    PageAddress address = resolve(href, baseUrl);

    if (isAllowed(address, origin)) {
      found.pushBack(address.url);
    }
  }

  return found;
}
