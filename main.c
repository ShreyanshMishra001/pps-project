/*
 * Project 11 : Automated Vehicle Toll Management System
 * Language   : C (console application)
 *
 * Features
 *  1. Vehicle registration & entry  (number, type, date, entry time)
 *  2. Toll calculation              (type-based rates + time-based discount)
 *  3. Transaction recording         (dynamic array of structures: malloc/realloc)
 *  4. Search & reports              (by vehicle number / by date, daily summary)
 *  5. Memory handling               (pointers, free on exit)
 *  6. File persistence              (save on exit, load at startup)
 *
 * Compile : gcc toll_system.c -o toll_system
 * Run     : ./toll_system
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define DATA_FILE      "toll_data.txt"
#define INITIAL_CAP    4          /* starting size of the dynamic array   */
#define NUM_TYPES      4

/* ---------- Vehicle types ---------- */
enum VehicleType { CAR = 1, TRUCK, BUS, BIKE };

/* Base toll rate (in Rs.) for each vehicle type; index 0 is unused */
const float BASE_RATE[NUM_TYPES + 1] = { 0.0f, 100.0f, 250.0f, 200.0f, 50.0f };
const char *TYPE_NAME[NUM_TYPES + 1] = { "", "Car", "Truck", "Bus", "Bike" };

/* ---------- Transaction record ---------- */
typedef struct {
    int   id;                 /* transaction number                       */
    char  vehicleNo[20];      /* e.g. UP78AB1234 (no spaces)              */
    int   type;               /* 1=Car 2=Truck 3=Bus 4=Bike               */
    char  date[11];           /* DD-MM-YYYY                               */
    int   hour;               /* entry time, 0-23                         */
    int   minute;             /* entry time, 0-59                         */
    float tollPaid;           /* final toll after discount                */
} Transaction;

/* ---------- Dynamic list (array of structures) ---------- */
typedef struct {
    Transaction *data;        /* heap array                               */
    int count;                /* records stored                           */
    int capacity;             /* records the array can hold               */
    int nextId;               /* next transaction id                      */
} TransactionList;

/* ================== Function prototypes ================== */
void  initList(TransactionList *list);
void  freeList(TransactionList *list);
int   addTransaction(TransactionList *list, const Transaction *t);
Transaction *createTransaction(int id, const char *vno, int type,
                               const char *date, int h, int m);
float calculateToll(int type, int hour);
const char *discountLabel(int hour);
void  registerVehicle(TransactionList *list);
void  searchByVehicle(const TransactionList *list);
void  searchByDate(const TransactionList *list);
void  dailySummary(const TransactionList *list);
void  displayAll(const TransactionList *list);
void  printHeader(void);
void  printRecord(const Transaction *t);
int   saveToFile(const TransactionList *list);
int   loadFromFile(TransactionList *list);
void  clearInput(void);
int   readInt(const char *prompt, int lo, int hi);
void  readVehicleNo(char *buf, int size);
void  readDate(char *buf);
int   validDate(const char *s);
void  toUpperStr(char *s);

/* ================== main ================== */
int main(void)
{
    TransactionList list;
    int choice;

    initList(&list);
    if (loadFromFile(&list))
        printf("Loaded %d previous transaction(s) from %s\n", list.count, DATA_FILE);

    do {
        printf("\n=========================================\n");
        printf("   AUTOMATED VEHICLE TOLL MANAGEMENT\n");
        printf("=========================================\n");
        printf(" 1. Register vehicle & collect toll\n");
        printf(" 2. Search transactions by vehicle number\n");
        printf(" 3. Search transactions by date\n");
        printf(" 4. Daily summary report\n");
        printf(" 5. Display all transactions\n");
        printf(" 6. Show toll rate chart\n");
        printf(" 0. Save & Exit\n");
        choice = readInt("Enter your choice: ", 0, 6);

        switch (choice) {
            case 1: registerVehicle(&list); break;
            case 2: searchByVehicle(&list); break;
            case 3: searchByDate(&list);    break;
            case 4: dailySummary(&list);    break;
            case 5: displayAll(&list);      break;
            case 6: {
                int i;
                printf("\n--- TOLL RATE CHART ---\n");
                printf("%-8s %10s\n", "Type", "Base (Rs)");
                for (i = 1; i <= NUM_TYPES; i++)
                    printf("%-8s %10.2f\n", TYPE_NAME[i], BASE_RATE[i]);
                printf("\nTime slabs:\n");
                printf("  22:00 - 05:59  Night off-peak : 25%% discount\n");
                printf("  10:00 - 15:59  Day off-peak   : 10%% discount\n");
                printf("  Other times    Peak hours     : no discount\n");
                break;
            }
            case 0:
                if (saveToFile(&list))
                    printf("Data saved to %s\n", DATA_FILE);
                else
                    printf("Warning: could not save data!\n");
                break;
        }
    } while (choice != 0);

    freeList(&list);          /* release heap memory on exit */
    printf("Memory freed. Thank you!\n");
    return 0;
}

/* ================== Memory / list handling ================== */

/* Allocate the initial array on the heap */
void initList(TransactionList *list)
{
    list->data = (Transaction *)malloc(INITIAL_CAP * sizeof(Transaction));
    if (list->data == NULL) {
        printf("Memory allocation failed!\n");
        exit(1);
    }
    list->count    = 0;
    list->capacity = INITIAL_CAP;
    list->nextId   = 1;
}

void freeList(TransactionList *list)
{
    free(list->data);
    list->data     = NULL;
    list->count    = 0;
    list->capacity = 0;
}

/* Returns a pointer to a newly allocated transaction record.
   The caller is responsible for free()-ing it. */
Transaction *createTransaction(int id, const char *vno, int type,
                               const char *date, int h, int m)
{
    Transaction *t = (Transaction *)malloc(sizeof(Transaction));
    if (t == NULL)
        return NULL;

    t->id = id;
    strncpy(t->vehicleNo, vno, sizeof(t->vehicleNo) - 1);
    t->vehicleNo[sizeof(t->vehicleNo) - 1] = '\0';
    t->type = type;
    strncpy(t->date, date, sizeof(t->date) - 1);
    t->date[sizeof(t->date) - 1] = '\0';
    t->hour     = h;
    t->minute   = m;
    t->tollPaid = calculateToll(type, h);
    return t;
}

/* Copy a record into the list, growing the array with realloc if full */
int addTransaction(TransactionList *list, const Transaction *t)
{
    if (list->count == list->capacity) {
        int newCap = list->capacity * 2;
        Transaction *tmp = (Transaction *)realloc(list->data,
                                                  newCap * sizeof(Transaction));
        if (tmp == NULL)
            return 0;                     /* old data is still valid */
        list->data     = tmp;
        list->capacity = newCap;
    }
    list->data[list->count++] = *t;
    if (t->id >= list->nextId)
        list->nextId = t->id + 1;
    return 1;
}

/* ================== Toll calculation ================== */

/* Returns the discount percentage for an entry hour (conditional slabs) */
static int discountPercent(int hour)
{
    if (hour >= 22 || hour < 6)       return 25;   /* night off-peak */
    else if (hour >= 10 && hour < 16) return 10;   /* day off-peak   */
    else                              return 0;    /* peak hours     */
}

const char *discountLabel(int hour)
{
    int d = discountPercent(hour);
    if (d == 25) return "Night off-peak (25% off)";
    if (d == 10) return "Day off-peak (10% off)";
    return "Peak hours (no discount)";
}

float calculateToll(int type, int hour)
{
    float base, toll;
    int disc;

    switch (type) {
        case CAR:   base = BASE_RATE[CAR];   break;
        case TRUCK: base = BASE_RATE[TRUCK]; break;
        case BUS:   base = BASE_RATE[BUS];   break;
        case BIKE:  base = BASE_RATE[BIKE];  break;
        default:    return 0.0f;
    }
    disc = discountPercent(hour);
    toll = base - (base * disc / 100.0f);
    return toll;
}

/* ================== Menu operations ================== */

void registerVehicle(TransactionList *list)
{
    char vno[20], date[11];
    int type, h, m;
    Transaction *t;

    printf("\n--- VEHICLE ENTRY ---\n");
    readVehicleNo(vno, sizeof(vno));

    printf("Vehicle type:  1.Car  2.Truck  3.Bus  4.Bike\n");
    type = readInt("Select type (1-4): ", 1, NUM_TYPES);

    readDate(date);
    h = readInt("Entry hour   (0-23): ", 0, 23);
    m = readInt("Entry minute (0-59): ", 0, 59);

    t = createTransaction(list->nextId, vno, type, date, h, m);
    if (t == NULL) {
        printf("Error: out of memory.\n");
        return;
    }

    if (addTransaction(list, t)) {
        printf("\n----------- TOLL RECEIPT -----------\n");
        printf("Transaction ID : %d\n", t->id);
        printf("Vehicle No     : %s\n", t->vehicleNo);
        printf("Vehicle Type   : %s\n", TYPE_NAME[t->type]);
        printf("Timestamp      : %s %02d:%02d\n", t->date, t->hour, t->minute);
        printf("Base Rate      : Rs. %.2f\n", BASE_RATE[t->type]);
        printf("Time Slab      : %s\n", discountLabel(t->hour));
        printf("TOLL PAID      : Rs. %.2f\n", t->tollPaid);
        printf("------------------------------------\n");
    } else {
        printf("Error: could not store transaction (memory).\n");
    }
    free(t);      /* the list holds its own copy */
}

void searchByVehicle(const TransactionList *list)
{
    char vno[20];
    int i, found = 0;
    const Transaction *p;

    printf("\n--- SEARCH BY VEHICLE NUMBER ---\n");
    readVehicleNo(vno, sizeof(vno));

    for (i = 0, p = list->data; i < list->count; i++, p++) {
        if (strcmp(p->vehicleNo, vno) == 0) {
            if (!found) printHeader();
            printRecord(p);
            found++;
        }
    }
    if (!found)
        printf("No transactions found for vehicle %s.\n", vno);
    else
        printf("%d record(s) found.\n", found);
}

void searchByDate(const TransactionList *list)
{
    char date[11];
    int i, found = 0;
    const Transaction *p;

    printf("\n--- SEARCH BY DATE ---\n");
    readDate(date);

    for (i = 0, p = list->data; i < list->count; i++, p++) {
        if (strcmp(p->date, date) == 0) {
            if (!found) printHeader();
            printRecord(p);
            found++;
        }
    }
    if (!found)
        printf("No transactions found on %s.\n", date);
    else
        printf("%d record(s) found.\n", found);
}

void dailySummary(const TransactionList *list)
{
    char date[11];
    int counts[NUM_TYPES + 1] = {0};
    float perType[NUM_TYPES + 1] = {0};
    int i, total = 0;
    float collection = 0;

    printf("\n--- DAILY SUMMARY REPORT ---\n");
    readDate(date);

    for (i = 0; i < list->count; i++) {
        if (strcmp(list->data[i].date, date) == 0) {
            int ty = list->data[i].type;
            counts[ty]++;
            perType[ty] += list->data[i].tollPaid;
            total++;
            collection += list->data[i].tollPaid;
        }
    }

    if (total == 0) {
        printf("No vehicles passed on %s.\n", date);
        return;
    }

    printf("\nSummary for %s\n", date);
    printf("%-8s %10s %14s\n", "Type", "Vehicles", "Collection(Rs)");
    printf("------------------------------------\n");
    for (i = 1; i <= NUM_TYPES; i++)
        printf("%-8s %10d %14.2f\n", TYPE_NAME[i], counts[i], perType[i]);
    printf("------------------------------------\n");
    printf("%-8s %10d %14.2f\n", "TOTAL", total, collection);
}

void displayAll(const TransactionList *list)
{
    int i;
    if (list->count == 0) {
        printf("\nNo transactions recorded yet.\n");
        return;
    }
    printHeader();
    for (i = 0; i < list->count; i++)
        printRecord(&list->data[i]);
    printf("Total records: %d\n", list->count);
}

void printHeader(void)
{
    printf("\n%-5s %-14s %-7s %-11s %-6s %10s\n",
           "ID", "Vehicle No", "Type", "Date", "Time", "Toll (Rs)");
    printf("-------------------------------------------------------------\n");
}

void printRecord(const Transaction *t)
{
    printf("%-5d %-14s %-7s %-11s %02d:%02d %10.2f\n",
           t->id, t->vehicleNo, TYPE_NAME[t->type],
           t->date, t->hour, t->minute, t->tollPaid);
}

/* ================== File handling ================== */

int saveToFile(const TransactionList *list)
{
    int i;
    FILE *fp = fopen(DATA_FILE, "w");
    if (fp == NULL)
        return 0;

    for (i = 0; i < list->count; i++) {
        const Transaction *t = &list->data[i];
        fprintf(fp, "%d %s %d %s %d %d %.2f\n",
                t->id, t->vehicleNo, t->type, t->date,
                t->hour, t->minute, t->tollPaid);
    }
    fclose(fp);
    return 1;
}

/* Returns 1 if a file existed and was read, else 0 */
int loadFromFile(TransactionList *list)
{
    FILE *fp = fopen(DATA_FILE, "r");
    Transaction t;

    if (fp == NULL)
        return 0;

    while (fscanf(fp, "%d %19s %d %10s %d %d %f",
                  &t.id, t.vehicleNo, &t.type, t.date,
                  &t.hour, &t.minute, &t.tollPaid) == 7) {
        if (t.type < 1 || t.type > NUM_TYPES)
            continue;                         /* skip corrupt lines */
        if (!addTransaction(list, &t))
            break;
    }
    fclose(fp);
    return 1;
}

/* ================== Input helpers ================== */

void clearInput(void)
{
    int c;
    while ((c = getchar()) != '\n' && c != EOF)
        ;
}

int readInt(const char *prompt, int lo, int hi)
{
    int val;
    while (1) {
        printf("%s", prompt);
        if (scanf("%d", &val) == 1 && val >= lo && val <= hi) {
            clearInput();
            return val;
        }
        if (feof(stdin)) { printf("\nInput ended.\n"); exit(0); }
        printf("Invalid input! Enter a number between %d and %d.\n", lo, hi);
        clearInput();
    }
}

void toUpperStr(char *s)
{
    for (; *s; s++)
        *s = (char)toupper((unsigned char)*s);
}

void readVehicleNo(char *buf, int size)
{
    int i, ok;
    while (1) {
        printf("Enter vehicle number (no spaces, e.g. UP78AB1234): ");
        if (scanf("%19s", buf) != 1) {
            if (feof(stdin)) { printf("\nInput ended.\n"); exit(0); }
            clearInput();
            continue;
        }
        clearInput();
        buf[size - 1] = '\0';
        toUpperStr(buf);
        ok = (strlen(buf) >= 4);
        for (i = 0; buf[i] != '\0' && ok; i++)
            if (!isalnum((unsigned char)buf[i]))
                ok = 0;
        if (ok) return;
        printf("Invalid vehicle number! Use letters/digits only (min 4 chars).\n");
    }
}

/* Validate format DD-MM-YYYY with sensible ranges */
int validDate(const char *s)
{
    int d, m, y;
    if (strlen(s) != 10 || s[2] != '-' || s[5] != '-')
        return 0;
    if (sscanf(s, "%d-%d-%d", &d, &m, &y) != 3)
        return 0;
    return (d >= 1 && d <= 31 && m >= 1 && m <= 12 && y >= 2000 && y <= 2100);
}

void readDate(char *buf)
{
    while (1) {
        printf("Enter date (DD-MM-YYYY): ");
        if (scanf("%10s", buf) != 1) {
            if (feof(stdin)) { printf("\nInput ended.\n"); exit(0); }
            clearInput();
            continue;
        }
        clearInput();
        if (validDate(buf)) return;
        printf("Invalid date! Use format DD-MM-YYYY (e.g. 27-10-2026).\n");
    }
}
