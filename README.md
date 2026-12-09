# Terminal Kanban Board (C Project)

## Project overview
Terminal Kanban Board is a Trello-style task management program that runs in a terminal. It organizes tasks into **To Do**, **Doing**, and **Done** columns. Each card stores a title, owner, and priority. The board is displayed using Unicode box-drawing characters and ANSI colours.

## Features
1. Three columns: To Do, Doing, Done.
2. Add a card with title, owner, and priority.
3. Move a card to another column.
4. Edit a card's title, owner, or priority.
5. Delete a card.
6. Enforce a maximum of three cards in Doing.
7. Save and load the board using file handling.
8. Redraw the board after every operation.
9. Colour priorities: High (red), Medium (yellow), Low (green).

## C concepts used
- **Structures:** `Card` stores each task; `FileHeader` stores save-file metadata.
- **Arrays:** a fixed-size array stores up to 100 cards.
- **Functions:** separate functions handle adding, moving, editing, deleting, drawing, and saving.
- **File handling:** `fopen`, `fread`, `fwrite`, `fclose`, `remove`, and `rename`.
- **Enums:** represent the three columns and three priority levels.

## Requirements
- A C compiler such as GCC or Clang.
- A terminal that supports UTF-8 and ANSI escape sequences (Windows Terminal, recent PowerShell, Linux terminal, or macOS Terminal).

## Compile and run

### Windows (MinGW GCC)
Open the project folder in VS Code, then open Terminal > New Terminal and run:

```bash
gcc -std=c11 -Wall -Wextra -pedantic main.c -o kanban.exe
.\kanban.exe
```

### Linux / macOS
```bash
gcc -std=c11 -Wall -Wextra -pedantic main.c -o kanban
./kanban
```

## How to use
1. Run the program.
2. Choose `1` to add a card. Enter its title, owner, and priority.
3. Use the card ID shown on the board to move, edit, or delete a card.
4. Choose `2` to move a card. The program will reject a move into Doing if it already contains three cards.
5. Choose `3` to edit a card.
6. Choose `4` to delete a card.
7. Choose `5` to list all cards.
8. Choose `0` to exit.

The program creates `kanban_board.dat` in the current working directory. Keep this file if you want your board to be available the next time you run the program. Do not delete it unless you want to reset your board.

## Project folder
```text
terminal_kanban_board/
├── main.c
└── README.md
```

## Notes
- The application supports up to 100 cards.
- The save file is a binary file intended for this program and build; it is not a human-readable text file.
- Run the executable from the same folder each time so it can find the saved board file.
