#include "nexcomp/research/html_extractor.hpp"

#include <cassert>
#include <string>

int main() {
    const std::string html = R"html(
      <html><head><title>C++ &amp; compiler &#50;0</title>
      <style>.hidden { display:none; }</style>
      <script>var ignored = "not documentation";</script></head>
      <body><header>Site header and account menu</header>
      <nav><a href="/one">Home</a> <a href="/two">Reference</a></nav>
      <main><h1>Fundamental types</h1>
      <p>C++ has fundamental types such as integers, floating-point types,
      character types, void and nullptr_t.</p>
      <p>The type <code>int</code> represents an integer value &amp; can be signed.</p>
      <div>Numeric entity: &#x41;.</div></main>
      <aside>Related pages and advertisements</aside>
      <footer>Copyright and footer navigation</footer></body></html>
    )html";

    const auto page = nexcomp::extract_html(html);
    assert(page.title == "C++ & compiler 20");
    assert(page.text.find("Fundamental types") != std::string::npos);
    assert(page.text.find("integers") != std::string::npos);
    assert(page.text.find("integer value & can be signed") != std::string::npos);
    assert(page.text.find("Numeric entity: A.") != std::string::npos);
    assert(page.text.find("Site header") == std::string::npos);
    assert(page.text.find("Reference") == std::string::npos);
    assert(page.text.find("Related pages") == std::string::npos);
    assert(page.text.find("Copyright") == std::string::npos);
    assert(page.text.find("not documentation") == std::string::npos);
    return 0;
}
