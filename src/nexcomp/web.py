from __future__ import annotations

import ipaddress
import re
import socket
import time
import urllib.error
import urllib.parse
import urllib.robotparser
import urllib.request
import xml.etree.ElementTree as ET
from html.parser import HTMLParser
from urllib.parse import urljoin, urlparse

USER_AGENT = "NEXCOMPResearchBot/0.1 (+https://github.com/a32435629-collab/NEXCOMP)"
MAX_BYTES = 2_000_000
TIMEOUT = 12
HOST_DELAY = 2.0
_last_request: dict[str, float] = {}
_robots: dict[str, urllib.robotparser.RobotFileParser] = {}


class TextExtractor(HTMLParser):
    def __init__(self):
        super().__init__(convert_charrefs=True)
        self.parts: list[str] = []
        self.title_parts: list[str] = []
        self.in_title = False
        self.skip_depth = 0

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == "title":
            self.in_title = True
        if tag in {"script", "style", "noscript", "svg", "nav", "footer"}:
            self.skip_depth += 1
        if tag in {"p", "div", "br", "li", "h1", "h2", "h3", "tr"}:
            self.parts.append("\n")

    def handle_endtag(self, tag):
        if tag == "title":
            self.in_title = False
        if tag in {"script", "style", "noscript", "svg", "nav", "footer"} and self.skip_depth:
            self.skip_depth -= 1
        if tag in {"p", "div", "br", "li", "h1", "h2", "h3", "tr"}:
            self.parts.append("\n")

    def handle_data(self, data):
        if self.in_title:
            self.title_parts.append(data)
        if not self.skip_depth:
            text = data.strip()
            if text:
                self.parts.append(text + " ")


def _public_http_url(url: str) -> bool:
    parsed = urlparse(url)
    if parsed.scheme not in {"http", "https"} or not parsed.hostname:
        return False
    if parsed.username or parsed.password:
        return False
    try:
        addresses = socket.getaddrinfo(parsed.hostname, parsed.port or (443 if parsed.scheme == "https" else 80))
        return all(not ipaddress.ip_address(item[4][0]).is_private
                   and not ipaddress.ip_address(item[4][0]).is_loopback
                   and not ipaddress.ip_address(item[4][0]).is_link_local
                   and not ipaddress.ip_address(item[4][0]).is_reserved
                   for item in addresses)
    except (OSError, ValueError):
        return False


def _request(url: str, accept: str = "*/*") -> tuple[bytes, str, str]:
    if not _public_http_url(url):
        raise ValueError("URL is not a permitted public HTTP(S) address")
    host = urlparse(url).netloc.lower()
    wait = HOST_DELAY - (time.monotonic() - _last_request.get(host, 0))
    if wait > 0:
        time.sleep(wait)
    req = urllib.request.Request(url, headers={
        "User-Agent": USER_AGENT,
        "Accept": accept,
    })
    with urllib.request.urlopen(req, timeout=TIMEOUT) as response:
        final_url = response.geturl()
        if not _public_http_url(final_url):
            raise ValueError("Redirect target is not a permitted public address")
        content_type = response.headers.get("Content-Type", "")
        data = response.read(MAX_BYTES + 1)
        _last_request[host] = time.monotonic()
    if len(data) > MAX_BYTES:
        raise ValueError("Response exceeded the 2 MB limit")
    return data, content_type, final_url


def allowed_by_robots(url: str) -> bool:
    parsed = urlparse(url)
    origin = f"{parsed.scheme}://{parsed.netloc}"
    if origin not in _robots:
        parser = urllib.robotparser.RobotFileParser()
        parser.set_url(urljoin(origin, "/robots.txt"))
        try:
            data, _, _ = _request(parser.url)
            parser.parse(data.decode("utf-8", "replace").splitlines())
        except Exception:
            # Fail closed when robots.txt cannot be checked.
            parser.parse(["User-agent: *", "Disallow: /"])
        _robots[origin] = parser
    return _robots[origin].can_fetch(USER_AGENT, url)


def search_web(query: str, limit: int = 8) -> list[dict[str, str]]:
    encoded = urllib.parse.urlencode({"q": query, "format": "rss"})
    url = "https://www.bing.com/search?" + encoded
    data, _, _ = _request(url, "application/rss+xml, application/xml;q=0.9")
    root = ET.fromstring(data)
    results = []
    for item in root.findall(".//item")[:limit]:
        link = (item.findtext("link") or "").strip()
        title = (item.findtext("title") or "").strip()
        description = re.sub(r"<[^>]+>", " ", item.findtext("description") or "")
        if link.startswith(("http://", "https://")):
            results.append({"url": link, "title": title, "description": description.strip()})
    return results


def fetch_page(url: str) -> dict[str, str]:
    if not allowed_by_robots(url):
        raise PermissionError("Disallowed by robots.txt")
    data, content_type, final_url = _request(url, "text/html,application/xhtml+xml;q=0.9")
    if "html" not in content_type.lower():
        raise ValueError(f"Unsupported content type: {content_type}")
    parser = TextExtractor()
    parser.feed(data.decode("utf-8", "replace"))
    body = re.sub(r"[ \t]+", " ", "".join(parser.parts))
    body = re.sub(r"\n\s*\n+", "\n\n", body).strip()
    title = re.sub(r"\s+", " ", " ".join(parser.title_parts)).strip()
    return {"url": final_url, "title": title or final_url, "body": body}
