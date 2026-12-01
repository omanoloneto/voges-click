# Working on Voges Click

Voges Click is being rewritten in C++ and Qt 6. Read [docs/qt/plan.md](docs/qt/plan.md) before starting any task.

- **New code goes in `native/`** and follows [docs/qt/engineering-rules.md](docs/qt/engineering-rules.md) to the letter: layers, SOLID, style, security, tests and the definition of done.
- **The Flutter app** (`lib/`, `test/` and the platform folders) is in maintenance until 2.0: bug fixes only, each with a test, and the same test ported to `native/` when that part exists there.
- **No new features** until the parity checklist of the plan is complete.
- Branch from an up-to-date `main` (`feature/…` or `fix/…`), Conventional Commits in Portuguese, rebase on `main` and run the tests again before merging.
