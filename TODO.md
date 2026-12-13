# Tiny-Budget TODOs

## Database

- [ ] Detach Database calls from User Interface calls by using `RequestIds`. UI checks for the Request ID and perform an action only when status is finished. This also allow for future background jobs to be integrated avoiding un-used UI callbacks.
- [ ] Add indexes on tables.
- [ ] Implement repositories and DTOs for `Account`, `Partner`, `Product`, `Transaction`, and `TransactionItem`.
- [ ] Implement repositories and DTOs for lookup tables (`Currency`, `AccountType`, `BookStatus`, and `Language`).
- [ ] Seed default lookup data (`Currency`, `AccountType`, `BookStatus`, and `Language`).

## User Interface

- [ ] Implement stores for `Account`, `Partner`, `Product`, `Transaction`, and lookup data.
- [ ] Define and implement `Account` views (list, view, create, edit) scoped to the active book.
- [ ] Define and implement `Partner` views (list, view, create, edit) scoped to the active book.
- [ ] Define and implement `Product` views (list, view, create, edit, parent hierarchy, validity dates) scoped to the active book.
- [ ] Define and implement `Transaction` and `TransactionItem` views (list, view, create, edit) scoped to the active book.
- [ ] Add `SideMenu` entries for `Accounts`, `Partners`, `Products`, and `Transactions` (enabled when a book is active).
- [ ] Add language selector UI.
- [ ] Add error modal popup when view data fails to load or is null.

## Events

- [ ] Focus an already open view window instead of opening duplicates when triggered from `SideMenu`.
- [ ] Notify open views when the active book changes.

## Logging

## Configuration

- [ ] Save and restore user settings (selected language and last active book).

## Core

- [ ] Implement profiling
- [ ] Cache i18n texts and invalidate only on "Reload"
- [ ] Add missing translation keys to locale files.