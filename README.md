# Movie Ticket Booking System

This project now matches the assignment more closely:

- the core logic is written in `C`
- bookings are stored using file handling in `bookings.dat`
- the same `C` code is compiled to `WebAssembly`
- the website uses the compiled `C` backend instead of a separate JavaScript-only booking engine

## Files

- `main.c` - main assignment source code
- `index.html` - GitHub Pages entry page
- `styles.css` - website styling
- `app.js` - frontend UI that calls the compiled C/WASM functions
- `movie_booking.js` - generated Emscripten loader
- `movie_booking.wasm` - generated WebAssembly binary
- `DA1_Movie_Ticket_Booking_System_Documentation.pdf` - assignment document

## Features

- display 3 movie shows
- 5 x 10 seat layout for each show
- prevent double booking
- generate booking receipt with booking ID, customer name, show, seats, and total amount
- store bookings in file
- view booking by booking ID
- occupancy report per show
- browser persistence through the Emscripten filesystem backed by IndexedDB

## Run the website locally

From the project folder:

```bash
cd /home/karun/Leetcode/movie-ticket-booking-system
python3 -m http.server 8000
```

Open:

```text
http://127.0.0.1:8000
```

Important:

- use a local server, not a direct `file://` open
- the site needs HTTP so the `.wasm` file loads correctly

## Run the native C program locally

Compile:

```bash
cd /home/karun/Leetcode/movie-ticket-booking-system
gcc -Wall -Wextra -pedantic main.c -o movie_booking
```

Run:

```bash
./movie_booking
```

## Rebuild the WASM files

If you edit `main.c`, rebuild the browser version with Emscripten:

```bash
source /tmp/emsdk/emsdk_env.sh
emcc /home/karun/Leetcode/movie-ticket-booking-system/main.c \
  -O2 \
  -sWASM=1 \
  -sFORCE_FILESYSTEM=1 \
  -sALLOW_MEMORY_GROWTH=1 \
  -sINVOKE_RUN=0 \
  -sEXIT_RUNTIME=0 \
  -sEXPORTED_RUNTIME_METHODS=FS,cwrap \
  -lidbfs.js \
  -o /home/karun/Leetcode/movie-ticket-booking-system/movie_booking.js
```

This generates:

- `movie_booking.js`
- `movie_booking.wasm`

## Deploy to GitHub Pages

### Recommended

1. Create a GitHub repository for this project.
2. Upload the contents of this folder as the repository root.
3. Open repository `Settings`.
4. Open `Pages`.
5. Set source to `Deploy from branch`.
6. Choose branch `main` and folder `/ (root)`.
7. Save and wait for the Pages URL.

### If you keep it inside a larger repo

GitHub Pages cannot directly deploy an arbitrary nested folder from a branch.

Use one of these approaches:

1. Copy the contents of this folder into the repository root of a dedicated project repo.
2. Copy the web files into a `/docs` folder and publish `/docs`.
3. Use a GitHub Actions workflow that publishes this subfolder.

## What was verified

- `main.c` compiles cleanly with `gcc -Wall -Wextra -pedantic`
- `app.js` passes `node --check`
- `index.html` parses correctly
- local HTTP serving returns `200 OK` for:
  - `index.html`
  - `movie_booking.js`
  - `movie_booking.wasm`

## Architecture

- frontend: `index.html` + `styles.css` + `app.js`
- backend logic: `main.c`
- web integration: `main.c` compiled into `movie_booking.wasm`
- persistence:
  - native run uses `bookings.dat`
  - browser run uses the Emscripten virtual filesystem synced to persistent browser storage

## Folder structure

```text
movie-ticket-booking-system/
├── README.md
├── DA1_Movie_Ticket_Booking_System_Documentation.pdf
├── main.c
├── index.html
├── styles.css
├── app.js
├── movie_booking.js
├── movie_booking.wasm
├── movie_booking
└── bookings.dat
```
