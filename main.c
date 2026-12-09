/*
 * Terminal Kanban Board
 * A Trello-style task board implemented in C.
 *
 * Build:
 *   GCC:   gcc -std=c11 -Wall -Wextra -pedantic main.c -o kanban
 *   Clang: clang -std=c11 -Wall -Wextra -pedantic main.c -o kanban
 *
 * Run:
 *   ./kanban          (Linux/macOS)
 *   kanban.exe        (Windows)
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define MAX_CARDS 100
#define TITLE_LEN 80
#define OWNER_LEN 50
#define DATA_FILE "kanban_board.dat"
#define TEMP_FILE "kanban_board.tmp"
#define BOX_WIDTH 34

/* ANSI colours */
#define RESET   "\x1b[0m"
#define RED     "\x1b[31m"
#define YELLOW  "\x1b[33m"
#define GREEN   "\x1b[32m"
#define CYAN    "\x1b[36m"
#define BOLD    "\x1b[1m"
#define MAGENTA "\x1b[35m"

typedef enum {
    TODO = 0,
    DOING = 1,
    DONE = 2
} Column;

typedef enum {
    LOW = 1,
    MEDIUM = 2,
    HIGH = 3
} Priority;

typedef struct {
    int id;
    char title[TITLE_LEN];
    char owner[OWNER_LEN];
    int column;
    int priority;
} Card;

typedef struct {
    char magic[8];
    int version;
    int count;
    int next_id;
} FileHeader;

static Card cards[MAX_CARDS];
static int card_count = 0;
static int next_id = 1;

static const char *column_name(int column) {
    switch (column) {
        case TODO: return "TO DO";
        case DOING: return "DOING";
        case DONE: return "DONE";
        default: return "UNKNOWN";
    }
}

static const char *priority_name(int priority) {
    switch (priority) {
        case HIGH: return "HIGH";
        case MEDIUM: return "MEDIUM";
        case LOW: return "LOW";
        default: return "UNKNOWN";
    }
}

static const char *priority_colour(int priority) {
    switch (priority) {
        case HIGH: return RED;
        case MEDIUM: return YELLOW;
        case LOW: return GREEN;
        default: return RESET;
    }
}

/* Enable UTF-8 and ANSI escape sequences in Windows Terminal/PowerShell. */
static void setup_terminal(void) {
#ifdef _WIN32
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    if (output != INVALID_HANDLE_VALUE && GetConsoleMode(output, &mode)) {
        SetConsoleMode(output, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
}

static void clear_screen(void) {
    printf("\x1b[2J\x1b[H");
}

static void pause_screen(void) {
    char line[8];
    printf("\nPress Enter to continue...");
    (void)fgets(line, sizeof(line), stdin);
}

/* Reads a complete line and safely removes the trailing newline. */
static void read_line(const char *prompt, char *buffer, size_t size) {
    size_t length;
    int ch;

    for (;;) {
        printf("%s", prompt);
        if (fgets(buffer, (int)size, stdin) == NULL) {
            buffer[0] = '\0';
            return;
        }

        length = strlen(buffer);
        if (length > 0 && buffer[length - 1] == '\n') {
            buffer[length - 1] = '\0';
        } else {
            while ((ch = getchar()) != '\n' && ch != EOF) {
                /* Discard excess input. */
            }
        }

        /* Remove a possible carriage return from Windows input. */
        length = strlen(buffer);
        if (length > 0 && buffer[length - 1] == '\r') {
            buffer[length - 1] = '\0';
        }

        if (buffer[0] != '\0') {
            return;
        }
        printf(RED "Input cannot be empty. Please try again.\n" RESET);
    }
}

static int read_int(const char *prompt, int minimum, int maximum) {
    char input[40];
    char *end;
    long value;

    for (;;) {
        printf("%s", prompt);
        if (fgets(input, sizeof(input), stdin) == NULL) {
            return minimum;
        }

        value = strtol(input, &end, 10);
        while (*end != '\0' && isspace((unsigned char)*end)) {
            end++;
        }

        if (end != input && *end == '\0' &&
            value >= minimum && value <= maximum) {
            return (int)value;
        }
        printf(RED "Enter a number from %d to %d.\n" RESET,
               minimum, maximum);
    }
}

static int count_in_column(int column) {
    int count = 0;
    int i;
    for (i = 0; i < card_count; i++) {
        if (cards[i].column == column) {
            count++;
        }
    }
    return count;
}

static int find_card_index(int id) {
    int i;
    for (i = 0; i < card_count; i++) {
        if (cards[i].id == id) {
            return i;
        }
    }
    return -1;
}

/* Save through a temporary file so an interrupted write is less likely
   to damage the previous board file. */
static int save_board(void) {
    FILE *file = fopen(TEMP_FILE, "wb");
    FileHeader header = {{'K','A','N','B','A','N','1','\0'}, 1,
                         card_count, next_id};

    if (file == NULL) {
        printf(RED "Error: could not create save file.\n" RESET);
        return 0;
    }

    if (fwrite(&header, sizeof(header), 1, file) != 1 ||
        (card_count > 0 &&
         fwrite(cards, sizeof(Card), (size_t)card_count, file) !=
         (size_t)card_count)) {
        fclose(file);
        remove(TEMP_FILE);
        printf(RED "Error: could not write board data.\n" RESET);
        return 0;
    }

    if (fclose(file) != 0) {
        remove(TEMP_FILE);
        printf(RED "Error: could not close save file.\n" RESET);
        return 0;
    }

    /* Replace the old file. */
    remove(DATA_FILE);
    if (rename(TEMP_FILE, DATA_FILE) != 0) {
        printf(RED "Error: could not update %s.\n" RESET, DATA_FILE);
        return 0;
    }
    return 1;
}

static void load_board(void) {
    FILE *file = fopen(DATA_FILE, "rb");
    FileHeader header;
    Card loaded[MAX_CARDS];
    int i;

    if (file == NULL) {
        return; /* First run: start with an empty board. */
    }

    if (fread(&header, sizeof(header), 1, file) != 1 ||
        memcmp(header.magic, "KANBAN1", 7) != 0 ||
        header.version != 1 ||
        header.count < 0 || header.count > MAX_CARDS) {
        printf(YELLOW "Warning: save file is invalid. Starting with an empty board.\n" RESET);
        fclose(file);
        return;
    }

    if (header.count > 0 &&
        fread(loaded, sizeof(Card), (size_t)header.count, file) !=
        (size_t)header.count) {
        printf(YELLOW "Warning: save file is incomplete. Starting with an empty board.\n" RESET);
        fclose(file);
        return;
    }
    fclose(file);

    for (i = 0; i < header.count; i++) {
        if (loaded[i].column < TODO || loaded[i].column > DONE ||
            loaded[i].priority < LOW || loaded[i].priority > HIGH ||
            loaded[i].id <= 0 ||
            memchr(loaded[i].title, '\0', TITLE_LEN) == NULL ||
            memchr(loaded[i].owner, '\0', OWNER_LEN) == NULL) {
            printf(YELLOW "Warning: save file contains invalid data. Starting empty.\n" RESET);
            return;
        }
    }

    memcpy(cards, loaded, (size_t)header.count * sizeof(Card));
    card_count = header.count;
    next_id = header.next_id > 0 ? header.next_id : 1;

    /* Enforce the Doing limit even if a file was manually altered. */
    if (count_in_column(DOING) > 3) {
        printf(YELLOW "Warning: Doing column exceeds its limit in the save file.\n" RESET);
    }
}

static void print_border(const char *left, const char *middle,
                         const char *right) {
    int i;
    printf("%s", left);
    for (i = 0; i < BOX_WIDTH; i++) {
        printf("─");
    }
    printf("%s", middle);
    for (i = 0; i < BOX_WIDTH; i++) {
        printf("─");
    }
    printf("%s", middle);
    for (i = 0; i < BOX_WIDTH; i++) {
        printf("─");
    }
    printf("%s\n", right);
}

/* Print a single line, clipping long text to fit the card box. */
static void box_line(const char *text) {
    int used = 0;
    const unsigned char *p = (const unsigned char *)text;

    printf("│");
    while (*p && used < BOX_WIDTH - 2) {
        putchar(*p++);
        used++;
    }
    while (used < BOX_WIDTH - 2) {
        putchar(' ');
        used++;
    }
    printf(" │");
}

static void print_card(const Card *card) {
    char line[160];

    printf("├");
    for (int i = 0; i < BOX_WIDTH; i++) printf("─");
    printf("┤\n");

    snprintf(line, sizeof(line), "#%d  %s", card->id, card->title);
    box_line(line);
    printf("\n");

    snprintf(line, sizeof(line), "Owner: %s", card->owner);
    box_line(line);
    printf("\n");

    printf("│ Priority: ");
    printf("%s%-8s%s", priority_colour(card->priority),
           priority_name(card->priority), RESET);
    printf("                 │\n");

    printf("├");
    for (int i = 0; i < BOX_WIDTH; i++) printf("─");
    printf("┤\n");
}

static void draw_board(void) {
    int column;
    int i;

    clear_screen();
    printf(BOLD CYAN "                 TERMINAL KANBAN BOARD\n" RESET);
    printf("       Organize tasks | Track progress | Stay productive\n\n");

    print_border("┌", "┬", "┐");
    printf("│%-*s│%-*s│%-*s│\n",
           BOX_WIDTH, " TO DO",
           BOX_WIDTH, " DOING (MAX 3)",
           BOX_WIDTH, " DONE");
    print_border("├", "┼", "┤");

    for (column = TODO; column <= DONE; column++) {
        printf(BOLD "%s (%d card%s)\n" RESET,
               column_name(column), count_in_column(column),
               count_in_column(column) == 1 ? "" : "s");

        if (count_in_column(column) == 0) {
            printf("  (No cards)\n");
        }

        for (i = 0; i < card_count; i++) {
            if (cards[i].column == column) {
                print_card(&cards[i]);
            }
        }
        if (column != DONE) {
            printf("\n");
        }
    }

    printf("\n" CYAN "Priority legend: " RESET);
    printf("%sHIGH%s  ", RED, RESET);
    printf("%sMEDIUM%s  ", YELLOW, RESET);
    printf("%sLOW%s\n\n", GREEN, RESET);
    printf("Saved automatically in: %s\n", DATA_FILE);
}

static int choose_priority(void) {
    printf("\nPriority:\n");
    printf("1. %sLow%s\n", GREEN, RESET);
    printf("2. %sMedium%s\n", YELLOW, RESET);
    printf("3. %sHigh%s\n", RED, RESET);
    return read_int("Choose priority: ", LOW, HIGH);
}

static void add_card(void) {
    Card card;

    if (card_count >= MAX_CARDS) {
        printf(RED "Board is full. Maximum cards: %d.\n" RESET, MAX_CARDS);
        return;
    }

    printf(BOLD "\n--- Add a new card ---\n" RESET);
    card.id = next_id++;
    read_line("Enter task title: ", card.title, sizeof(card.title));
    read_line("Enter owner name: ", card.owner, sizeof(card.owner));
    card.priority = choose_priority();
    card.column = TODO;

    cards[card_count++] = card;
    if (save_board()) {
        printf(GREEN "\nCard added and board saved successfully.\n" RESET);
    }
}

static void list_cards(void) {
    int i;
    if (card_count == 0) {
        printf("There are no cards on the board.\n");
        return;
    }

    printf("\n%-5s %-28s %-18s %-10s %-8s\n",
           "ID", "TITLE", "OWNER", "COLUMN", "PRIORITY");
    printf("--------------------------------------------------------------------------\n");
    for (i = 0; i < card_count; i++) {
        printf("%-5d %-28.28s %-18.18s %-10s ",
               cards[i].id, cards[i].title, cards[i].owner,
               column_name(cards[i].column));
        printf("%s%-8s%s\n", priority_colour(cards[i].priority),
               priority_name(cards[i].priority), RESET);
    }
}

static void move_card(void) {
    int id, index, destination;

    if (card_count == 0) {
        printf("No cards available to move.\n");
        return;
    }

    list_cards();
    id = read_int("\nEnter card ID to move: ", 1, 1000000000);
    index = find_card_index(id);

    if (index < 0) {
        printf(RED "Card ID not found.\n" RESET);
        return;
    }

    printf("\nMove to:\n1. To Do\n2. Doing\n3. Done\n");
    destination = read_int("Choose destination: ", 1, 3) - 1;

    if (destination == DOING &&
        cards[index].column != DOING &&
        count_in_column(DOING) >= 3) {
        printf(RED "Cannot move card: Doing already has 3 cards.\n" RESET);
        return;
    }

    cards[index].column = destination;
    if (save_board()) {
        printf(GREEN "Card moved and board saved.\n" RESET);
    }
}

static void edit_card(void) {
    int id, index, choice;
    char new_title[TITLE_LEN];
    char new_owner[OWNER_LEN];

    if (card_count == 0) {
        printf("No cards available to edit.\n");
        return;
    }

    list_cards();
    id = read_int("\nEnter card ID to edit: ", 1, 1000000000);
    index = find_card_index(id);

    if (index < 0) {
        printf(RED "Card ID not found.\n" RESET);
        return;
    }

    printf("\n1. Edit title\n2. Edit owner\n3. Edit priority\n4. Edit all details\n");
    choice = read_int("Choose what to edit: ", 1, 4);

    if (choice == 1 || choice == 4) {
        read_line("New title: ", new_title, sizeof(new_title));
        strcpy(cards[index].title, new_title);
    }
    if (choice == 2 || choice == 4) {
        read_line("New owner: ", new_owner, sizeof(new_owner));
        strcpy(cards[index].owner, new_owner);
    }
    if (choice == 3 || choice == 4) {
        cards[index].priority = choose_priority();
    }

    if (save_board()) {
        printf(GREEN "Card updated and board saved.\n" RESET);
    }
}

static void delete_card(void) {
    int id, index, i;
    char answer[8];

    if (card_count == 0) {
        printf("No cards available to delete.\n");
        return;
    }

    list_cards();
    id = read_int("\nEnter card ID to delete: ", 1, 1000000000);
    index = find_card_index(id);

    if (index < 0) {
        printf(RED "Card ID not found.\n" RESET);
        return;
    }

    printf("Delete \"%s\"? (y/n): ", cards[index].title);
    if (fgets(answer, sizeof(answer), stdin) == NULL ||
        (answer[0] != 'y' && answer[0] != 'Y')) {
        printf("Delete cancelled.\n");
        return;
    }

    for (i = index; i < card_count - 1; i++) {
        cards[i] = cards[i + 1];
    }
    card_count--;

    if (save_board()) {
        printf(GREEN "Card deleted and board saved.\n" RESET);
    }
}

static void show_menu(void) {
    printf(BOLD MAGENTA "============== MENU ==============\n" RESET);
    printf("1. Add a card\n");
    printf("2. Move a card\n");
    printf("3. Edit a card\n");
    printf("4. Delete a card\n");
    printf("5. List all cards\n");
    printf("6. Refresh board\n");
    printf("0. Exit\n");
    printf("==================================\n");
}

int main(void) {
    int choice;

    setup_terminal();
    load_board();

    for (;;) {
        draw_board();
        show_menu();
        choice = read_int("Enter your choice: ", 0, 6);

        if (choice == 0) {
            (void)save_board();
            printf(GREEN "\nBoard saved. Goodbye!\n" RESET);
            break;
        }

        switch (choice) {
            case 1: add_card(); break;
            case 2: move_card(); break;
            case 3: edit_card(); break;
            case 4: delete_card(); break;
            case 5: list_cards(); break;
            case 6: break;
            default: break;
        }

        /* Redraw after each operation so every change is visible. */
        if (choice != 6) {
            pause_screen();
        }
    }

    return 0;
}
