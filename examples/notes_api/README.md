# Notes web service

A small JSON API: list notes, add one, mark one done. The routes, the shared state (a `Mutex`)
and a test are in one file, with no packages to install.

```sh
./ail run examples/notes_api          # starts it, sends a few requests, stops
./ail run examples/notes_api serve    # stays up on http://127.0.0.1:8080
```

Output of the first:

```text
POST /notes 201 {"id":1,"text":"buy milk","done":false}
POST /notes 201 {"id":2,"text":"write the report","done":false}
POST /notes 400 a note needs some text
POST /notes/1/done 200 {"id":1,"text":"buy milk","done":true}
POST /notes/9/done 404 not found
GET /notes 200 [{"id":1,"text":"buy milk","done":true},{"id":2,"text":"write the report","done":false}]
```

With `serve` running:

```sh
curl -d 'buy milk' http://127.0.0.1:8080/notes
curl -X POST http://127.0.0.1:8080/notes/1/done
curl http://127.0.0.1:8080/notes
```
