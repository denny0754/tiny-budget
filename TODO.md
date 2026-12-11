# Tiny-Budget TODOs

## Database

- [ ] Detach Database calls from User Interface calls by using `RequestIds`. UI checks for the Request ID and perform an action only when status is finished. This also allow for future background jobs to be integrated avoiding un-used UI callbacks.
- [ ] Add indexes on tables.

## User Interface

## Events

## Logging

## Configuration

## Core

- [ ] Implement profiling
- [ ] Cache i18n texts and invalidate only on "Reload"