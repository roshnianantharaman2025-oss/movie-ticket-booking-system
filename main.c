#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define EXPORT
#endif

#define ROWS 5
#define COLS 10
#define SHOWS 3
#define MAX_BOOKING_SEATS 10
#define PRICE 150

typedef struct Booking {
    int bookingID;
    char name[50];
    int showID;
    int seats[MAX_BOOKING_SEATS];
    int seatCount;
    float totalAmount;
} Booking;

static const char *SHOW_NAMES[SHOWS] = {
    "Avengers",
    "Inception",
    "Interstellar"
};

static int seats[SHOWS][ROWS][COLS];
static int nextBookingID = 1000;
static int systemInitialized = 0;
static char messageBuffer[1024];

static void clearSeats(void) {
    for (int show = 0; show < SHOWS; show++) {
        for (int row = 0; row < ROWS; row++) {
            for (int col = 0; col < COLS; col++) {
                seats[show][row][col] = 0;
            }
        }
    }
}

static int isValidShowIndex(int showIndex) {
    return showIndex >= 0 && showIndex < SHOWS;
}

static int isValidSeatPosition(int row, int col) {
    return row >= 0 && row < ROWS && col >= 0 && col < COLS;
}

static void resetMessageBuffer(void) {
    messageBuffer[0] = '\0';
}

static int parseSeatNumber(int seatNumber, int *row, int *col) {
    if (seatNumber < 0 || seatNumber >= (ROWS * COLS)) {
        return 0;
    }

    *row = seatNumber / COLS;
    *col = seatNumber % COLS;
    return 1;
}

static int seatNumberToLabel(int seatNumber, char *buffer, size_t bufferSize) {
    int row;
    int col;

    if (!parseSeatNumber(seatNumber, &row, &col)) {
        return 0;
    }

    snprintf(buffer, bufferSize, "%c%d", 'A' + row, col + 1);
    return 1;
}

static int loadBookingsFromFile(void) {
    FILE *fp = fopen("bookings.dat", "rb");
    Booking booking;
    int loadedCount = 0;

    clearSeats();
    nextBookingID = 1000;

    if (fp == NULL) {
        return 0;
    }

    while (fread(&booking, sizeof(booking), 1, fp) == 1) {
        if (!isValidShowIndex(booking.showID)) {
            continue;
        }

        for (int index = 0; index < booking.seatCount; index++) {
            int row;
            int col;

            if (parseSeatNumber(booking.seats[index], &row, &col)) {
                seats[booking.showID][row][col] = 1;
            }
        }

        if (booking.bookingID >= nextBookingID) {
            nextBookingID = booking.bookingID + 1;
        }

        loadedCount++;
    }

    fclose(fp);
    return loadedCount;
}

static int saveBooking(const Booking *booking) {
    FILE *fp = fopen("bookings.dat", "ab");
    if (fp == NULL) {
        return 0;
    }

    fwrite(booking, sizeof(*booking), 1, fp);
    fclose(fp);
    return 1;
}

static int readInt(const char *prompt, int *value) {
    int status;

    printf("%s", prompt);
    status = scanf("%d", value);

    if (status == EOF) {
        return -1;
    }

    if (status != 1) {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
        return 0;
    }

    return 1;
}

static int readName(char *buffer, size_t bufferSize) {
    int ch;
    size_t length;

    while ((ch = getchar()) == '\n') {
    }

    if (ch == EOF) {
        return 0;
    }

    ungetc(ch, stdin);

    if (fgets(buffer, (int)bufferSize, stdin) == NULL) {
        return 0;
    }

    length = strlen(buffer);
    if (length > 0 && buffer[length - 1] == '\n') {
        buffer[length - 1] = '\0';
    }

    if (buffer[0] == '\0') {
        return 0;
    }

    return 1;
}

static void printSeatList(const Booking *booking) {
    char label[8];

    for (int index = 0; index < booking->seatCount; index++) {
        if (seatNumberToLabel(booking->seats[index], label, sizeof(label))) {
            printf("%s ", label);
        }
    }
}

static int bookTicketCore(const char *name, int showIndex, const int *seatNumbers, int seatCount, Booking *createdBooking, char *errorBuffer, size_t errorBufferSize) {
    Booking booking;

    if (name == NULL || name[0] == '\0') {
        snprintf(errorBuffer, errorBufferSize, "Customer name is required.");
        return 0;
    }

    if (!isValidShowIndex(showIndex)) {
        snprintf(errorBuffer, errorBufferSize, "Invalid show selection.");
        return 0;
    }

    if (seatCount <= 0 || seatCount > MAX_BOOKING_SEATS) {
        snprintf(errorBuffer, errorBufferSize, "Seat count must be between 1 and 10.");
        return 0;
    }

    for (int index = 0; index < seatCount; index++) {
        int row;
        int col;

        if (!parseSeatNumber(seatNumbers[index], &row, &col)) {
            snprintf(errorBuffer, errorBufferSize, "Seat number %d is invalid.", seatNumbers[index]);
            return 0;
        }

        if (seats[showIndex][row][col] == 1) {
            char label[8];
            seatNumberToLabel(seatNumbers[index], label, sizeof(label));
            snprintf(errorBuffer, errorBufferSize, "Seat %s is already booked.", label);
            return 0;
        }

        for (int duplicate = index + 1; duplicate < seatCount; duplicate++) {
            if (seatNumbers[index] == seatNumbers[duplicate]) {
                snprintf(errorBuffer, errorBufferSize, "Duplicate seat selection is not allowed.");
                return 0;
            }
        }
    }

    memset(&booking, 0, sizeof(booking));
    booking.bookingID = nextBookingID++;
    booking.showID = showIndex;
    booking.seatCount = seatCount;
    booking.totalAmount = (float)(seatCount * PRICE);
    strncpy(booking.name, name, sizeof(booking.name) - 1);

    for (int index = 0; index < seatCount; index++) {
        int row;
        int col;

        booking.seats[index] = seatNumbers[index];
        parseSeatNumber(seatNumbers[index], &row, &col);
        seats[showIndex][row][col] = 1;
    }

    if (!saveBooking(&booking)) {
        for (int index = 0; index < seatCount; index++) {
            int row;
            int col;
            parseSeatNumber(seatNumbers[index], &row, &col);
            seats[showIndex][row][col] = 0;
        }
        nextBookingID--;
        snprintf(errorBuffer, errorBufferSize, "Unable to save booking file.");
        return 0;
    }

    if (createdBooking != NULL) {
        *createdBooking = booking;
    }

    return 1;
}

static int findBookingByID(int bookingID, Booking *result) {
    FILE *fp = fopen("bookings.dat", "rb");
    Booking booking;

    if (fp == NULL) {
        return 0;
    }

    while (fread(&booking, sizeof(booking), 1, fp) == 1) {
        if (booking.bookingID == bookingID) {
            if (result != NULL) {
                *result = booking;
            }
            fclose(fp);
            return 1;
        }
    }

    fclose(fp);
    return 0;
}

static int countBookingsInFile(void) {
    FILE *fp = fopen("bookings.dat", "rb");
    Booking booking;
    int count = 0;

    if (fp == NULL) {
        return 0;
    }

    while (fread(&booking, sizeof(booking), 1, fp) == 1) {
        count++;
    }

    fclose(fp);
    return count;
}

static void formatBookingDetails(const Booking *booking, char *buffer, size_t bufferSize) {
    char seatPart[256];
    seatPart[0] = '\0';

    for (int index = 0; index < booking->seatCount; index++) {
        char label[8];
        char fragment[16];

        if (seatNumberToLabel(booking->seats[index], label, sizeof(label))) {
            snprintf(fragment, sizeof(fragment), "%s%s", index == 0 ? "" : ", ", label);
            strncat(seatPart, fragment, sizeof(seatPart) - strlen(seatPart) - 1);
        }
    }

    snprintf(
        buffer,
        bufferSize,
        "Booking ID: %d\nName: %s\nShow: %s\nSeats: %s\nSeat Count: %d\nTotal Amount: %.2f",
        booking->bookingID,
        booking->name,
        SHOW_NAMES[booking->showID],
        seatPart,
        booking->seatCount,
        booking->totalAmount
    );
}

EXPORT void initializeSystem(void) {
    loadBookingsFromFile();
    systemInitialized = 1;
}

EXPORT int getTotalShows(void) {
    return SHOWS;
}

EXPORT int getTotalSeatsPerShow(void) {
    return ROWS * COLS;
}

EXPORT const char *getShowName(int showIndex) {
    if (!isValidShowIndex(showIndex)) {
        return "";
    }
    return SHOW_NAMES[showIndex];
}

EXPORT int getSeatStatus(int showIndex, int row, int col) {
    if (!isValidShowIndex(showIndex) || !isValidSeatPosition(row, col)) {
        return -1;
    }
    return seats[showIndex][row][col];
}

EXPORT int getBookedSeatCount(int showIndex) {
    int booked = 0;

    if (!isValidShowIndex(showIndex)) {
        return 0;
    }

    for (int row = 0; row < ROWS; row++) {
        for (int col = 0; col < COLS; col++) {
            if (seats[showIndex][row][col] == 1) {
                booked++;
            }
        }
    }

    return booked;
}

EXPORT int getBookingCount(void) {
    return countBookingsInFile();
}

EXPORT const char *createBookingFromCsv(const char *name, int showIndex, const char *seatCsv) {
    int seatNumbers[MAX_BOOKING_SEATS];
    int seatCount = 0;
    Booking booking;
    char csvCopy[128];
    char *token;

    resetMessageBuffer();

    if (seatCsv == NULL || seatCsv[0] == '\0') {
        snprintf(messageBuffer, sizeof(messageBuffer), "No seats selected.");
        return messageBuffer;
    }

    strncpy(csvCopy, seatCsv, sizeof(csvCopy) - 1);
    csvCopy[sizeof(csvCopy) - 1] = '\0';

    token = strtok(csvCopy, ",");
    while (token != NULL) {
        if (seatCount >= MAX_BOOKING_SEATS) {
            snprintf(messageBuffer, sizeof(messageBuffer), "A maximum of 10 seats can be booked.");
            return messageBuffer;
        }

        seatNumbers[seatCount++] = atoi(token);
        token = strtok(NULL, ",");
    }

    if (!bookTicketCore(name, showIndex, seatNumbers, seatCount, &booking, messageBuffer, sizeof(messageBuffer))) {
        return messageBuffer;
    }

    formatBookingDetails(&booking, messageBuffer, sizeof(messageBuffer));
    return messageBuffer;
}

EXPORT const char *getBookingDetails(int bookingID) {
    Booking booking;

    resetMessageBuffer();

    if (!findBookingByID(bookingID, &booking)) {
        snprintf(messageBuffer, sizeof(messageBuffer), "Booking not found.");
        return messageBuffer;
    }

    formatBookingDetails(&booking, messageBuffer, sizeof(messageBuffer));
    return messageBuffer;
}

EXPORT void syncStateFromFile(void) {
    loadBookingsFromFile();
}

void displayShows(void) {
    printf("\nAvailable Shows:\n");
    for (int show = 0; show < SHOWS; show++) {
        printf("%d. %s\n", show + 1, SHOW_NAMES[show]);
    }
}

void displaySeats(int showIndex) {
    printf("\nSeat Layout for %s (0 = Available, 1 = Booked):\n", SHOW_NAMES[showIndex]);
    for (int row = 0; row < ROWS; row++) {
        for (int col = 0; col < COLS; col++) {
            printf("%d ", seats[showIndex][row][col]);
        }
        printf("\n");
    }
}

void bookTicket(void) {
    Booking booking;
    int showNumber;
    int seatCount;
    int seatNumbers[MAX_BOOKING_SEATS];
    char name[50];
    char errorMessage[256];

    displayShows();

    {
        int readStatus = readInt("Select show (1-3): ", &showNumber);
        if (readStatus == -1) {
            return;
        }
        if (readStatus == 0) {
            printf("Invalid show selection!\n");
            return;
        }
    }

    if (showNumber < 1 || showNumber > SHOWS) {
        printf("Invalid show selection!\n");
        return;
    }

    displaySeats(showNumber - 1);

    printf("Enter your name: ");
    if (!readName(name, sizeof(name))) {
        printf("Invalid customer name!\n");
        return;
    }

    {
        int readStatus = readInt("Enter number of seats (1-10): ", &seatCount);
        if (readStatus == -1) {
            return;
        }
        if (readStatus == 0) {
            printf("Invalid number of seats!\n");
            return;
        }
    }

    if (seatCount <= 0 || seatCount > MAX_BOOKING_SEATS) {
        printf("Invalid number of seats!\n");
        return;
    }

    for (int index = 0; index < seatCount; index++) {
        int row;
        int col;

        int rowStatus = readInt("Enter row (0-4): ", &row);
        int colStatus;

        if (rowStatus == -1) {
            return;
        }

        colStatus = readInt("Enter column (0-9): ", &col);
        if (colStatus == -1) {
            return;
        }

        if (rowStatus == 0 || colStatus == 0) {
            printf("Seat invalid or already booked! Try again.\n");
            index--;
            continue;
        }

        if (!isValidSeatPosition(row, col) || seats[showNumber - 1][row][col] == 1) {
            printf("Seat invalid or already booked! Try again.\n");
            index--;
            continue;
        }

        seatNumbers[index] = (row * COLS) + col;
    }

    if (!bookTicketCore(name, showNumber - 1, seatNumbers, seatCount, &booking, errorMessage, sizeof(errorMessage))) {
        printf("%s\n", errorMessage);
        return;
    }

    printf("\n--- BOOKING CONFIRMED ---\n");
    printf("Booking ID: %d\n", booking.bookingID);
    printf("Name: %s\n", booking.name);
    printf("Show: %s\n", SHOW_NAMES[booking.showID]);
    printf("Seats: ");
    printSeatList(&booking);
    printf("\nTotal Amount: %.2f\n", booking.totalAmount);
}

void viewBooking(void) {
    Booking booking;
    int bookingID;

    {
        int readStatus = readInt("Enter Booking ID: ", &bookingID);
        if (readStatus == -1) {
            return;
        }
        if (readStatus == 0) {
            printf("Invalid Booking ID!\n");
            return;
        }
    }

    if (!findBookingByID(bookingID, &booking)) {
        printf("Booking not found!\n");
        return;
    }

    printf("\n--- BOOKING DETAILS ---\n");
    printf("Name: %s\n", booking.name);
    printf("Show: %s\n", SHOW_NAMES[booking.showID]);
    printf("Seats: ");
    printSeatList(&booking);
    printf("\nTotal Amount: %.2f\n", booking.totalAmount);
}

void occupancyReport(void) {
    for (int show = 0; show < SHOWS; show++) {
        int booked = getBookedSeatCount(show);
        int total = ROWS * COLS;

        printf("\n%s Report:\n", SHOW_NAMES[show]);
        printf("Total Seats: %d\n", total);
        printf("Booked Seats: %d\n", booked);
        printf("Available Seats: %d\n", total - booked);
        printf("Occupancy: %.2f%%\n", (booked * 100.0f) / total);
    }
}

int main(void) {
    int choice;

    if (!systemInitialized) {
        initializeSystem();
    }

    while (1) {
        printf("\n===== MOVIE TICKET BOOKING SYSTEM =====\n");
        printf("1. Display Shows\n");
        printf("2. Book Ticket\n");
        printf("3. View Booking\n");
        printf("4. Occupancy Report\n");
        printf("5. Exit\n");

        {
            int readStatus = readInt("Enter your choice: ", &choice);
            if (readStatus == -1) {
                return 0;
            }
            if (readStatus == 0) {
                printf("Invalid choice! Try again.\n");
                continue;
            }
        }

        switch (choice) {
            case 1:
                displayShows();
                break;
            case 2:
                bookTicket();
                break;
            case 3:
                viewBooking();
                break;
            case 4:
                occupancyReport();
                break;
            case 5:
                return 0;
            default:
                printf("Invalid choice! Try again.\n");
        }
    }
}
