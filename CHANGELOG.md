# Changelog

## [0.2.0](https://github.com/spgame-io/SPSocket/compare/v0.1.0...v0.2.0) (2026-12-24)


### ⚠ BREAKING CHANGES

* **transport:** The client and server TCP outbound queues now cap queued frame data at 16 KiB including headers. Frames and batches above that budget that previously fit are now rejected.

### Features

* **build:** add multi-architecture static SDK releases ([#6](https://github.com/spgame-io/SPSocket/issues/6)) ([43fc24b](https://github.com/spgame-io/SPSocket/commit/43fc24be3e7788c5be007da3197b7e96d0961812))
* **transport:** add a TCP server and UDP sockets ([#5](https://github.com/spgame-io/SPSocket/issues/5)) ([221a736](https://github.com/spgame-io/SPSocket/commit/221a736c4339bd84d5d5e8f6dcd78c4f00ccef81))
