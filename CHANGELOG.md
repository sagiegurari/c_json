## CHANGELOG

### v0.3.2 (2026-12-28)

* Require CMake 3.16
* Update GitHub Actions (checkout v4, CodeQL v3, macos-26-intel)
* Fix void prototypes
* Fix unchecked mallocs and NULL dereferences
* Fix signed char usage in ctype calls
* Fix parsing of trailing whitespaces, exponent numbers and escaped slash
* Fix acceptance of incomplete objects/arrays, trailing separators and invalid numbers/unicode escapes
* Fix unicode escape offset calculation
* Fix memory leak on stringify object error and escape control characters when stringifying
* Fix malformed JSON in example and tests

### v0.3.1 (2023-10-22)

* Fix unicode escape detection

### v0.3.0 (2023-09-25)

* Make numeric stringify be compatible with standard json libraries

### v0.2.0 (2023-02-06)

* Renamed release function

### v0.1.0 (2023-02-06)

* Initial release
