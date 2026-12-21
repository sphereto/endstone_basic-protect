# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Initial plugin setup.
- Log engine groundwork (no commands or logging yet): a write buffer that groups events by chunk, a SQLite log database
  (WAL mode, versioned format, indexed by position and actor), and the filter syntax for future commands
  (`u:` `t:` `r:` `a:` `i:` `e:` `d:`).
