#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "smm_common.h"
#include "smm_database.h"
#include "smm_object.h"

#define BOARDFILEPATH "marbleBoardConfig.txt"
#define FOODFILEPATH "marbleFoodConfig.txt"
#define FESTFILEPATH "marbleFestConfig.txt"

typedef struct {
    char name[MAX_CHARNAME];
    int position;
    int experimentTarget;
    long long credits;
    long long energy;
} Player;

static const char *const gradeNames[] = {
    "A+", "A0", "A-", "B+", "B0", "B-", "C+", "C0", "C-"
};
static const int gradePoints[] = {43, 40, 37, 33, 30, 27, 23, 20, 17};

static int readNumber(char **cursor, int *value)
{
    char *end;
    long number;

    errno = 0;
    number = strtol(*cursor, &end, 10);
    if (end == *cursor || errno == ERANGE || number < INT_MIN || number > INT_MAX ||
        (*end != '\0' && strchr(" \t", *end) == NULL))
        return 0;

    *cursor = end;
    *value = (int)number;
    return 1;
}

static SmmObject *parseConfigEntry(char *line, int list)
{
    size_t nameLength = strcspn(line, " \t\v\f");
    char *fields;
    int energy;

    if (nameLength == 0 || nameLength >= MAX_CHARNAME)
        return NULL;
    if (list == LISTNO_FESTCARD)
        return line[nameLength] == '\0' ? smmObj_create(line, 0, 0, 0, 0) : NULL;
    if (line[nameLength] == '\0')
        return NULL;

    line[nameLength] = '\0';
    fields = line + nameLength + 1;
    if (list == LISTNO_NODE) {
        int type, credit;

        if (!readNumber(&fields, &type) || !readNumber(&fields, &credit) ||
            !readNumber(&fields, &energy) || fields[strspn(fields, " \t")] != '\0' ||
            type < NODE_LECTURE || type > NODE_FESTIVAL)
            return NULL;
        if (type != NODE_LECTURE)
            credit = 0;
        if (type > NODE_HOME)
            energy = 0;
        if (credit < 0 || energy < 0)
            return NULL;
        return smmObj_create(line, type, credit, energy, 0);
    }

    if (!readNumber(&fields, &energy) || fields[strspn(fields, " \t")] != '\0')
        return NULL;
    return smmObj_create(line, 0, 0, energy, 0);
}

static int loadConfig(const char *path, int list)
{
    FILE *fp = fopen(path, "r");
    char line[MAX_CHARNAME + 64];
    size_t lineNumber = 0;

    if (fp == NULL) {
        perror(path);
        return -1;
    }

    while (fgets(line, sizeof line, fp) != NULL) {
        char *entry = line;
        SmmObject *object = NULL;

        ++lineNumber;
        if (strchr(line, '\n') != NULL || feof(fp)) {
            line[strcspn(line, "\r\n")] = '\0';
            if (lineNumber == 1 && strncmp(entry, "\xEF\xBB\xBF", 3) == 0)
                entry += 3;
            entry += strspn(entry, " \t");
            if (*entry == '\0' && list != LISTNO_NODE)
                continue;
            object = parseConfigEntry(entry, list);
        }

        if (list == LISTNO_NODE && lineNumber == 1 &&
            (object == NULL || smmObj_type(object) != NODE_HOME)) {
            fprintf(stderr, "%s:1: the first entry must be a home node (type %d).\n",
                    path, NODE_HOME);
            free(object);
            fclose(fp);
            return -1;
        }

        if (object == NULL || smmdb_addTail(list, object) != 0) {
            fprintf(stderr, "%s:%zu: could not load entry\n", path, lineNumber);
            free(object);
            fclose(fp);
            return -1;
        }
    }

    if (ferror(fp)) {
        perror(path);
        fclose(fp);
        return -1;
    }

    fclose(fp);
    if (smmdb_len(list) == 0) {
        fprintf(stderr, "%s contains no entries.\n", path);
        return -1;
    }
    return smmdb_len(list);
}

/* Returns -1 at EOF, 0 for an overlong line, and 1 for a complete answer. */
static int readInput(char *text, int size)
{
    int c;

    fflush(stdout);
    if (fgets(text, size, stdin) == NULL)
        return -1;
    if (strchr(text, '\n') == NULL && !feof(stdin)) {
        c = getchar();
        if (c != '\n' && c != EOF) {
            while ((c = getchar()) != '\n' && c != EOF)
                ;
            return 0;
        }
    }
    text[strcspn(text, "\r\n")] = '\0';
    return 1;
}

static int readPlayerCount(void)
{
    char input[64];

    for (;;) {
        char *cursor = input;
        int count;
        int result;

        printf("Number of players: ");
        result = readInput(input, sizeof input);
        if (result < 0)
            return 0;
        if (result > 0 && readNumber(&cursor, &count) &&
            cursor[strspn(cursor, " \t")] == '\0' &&
            count > 0 && count <= INT_MAX - LISTNO_OFFSET_GRADE)
            return count;
        puts("Enter a positive player count.");
    }
}

static int readPlayerNames(Player players[], int count, int initialEnergy)
{
    for (int i = 0; i < count; ++i) {
        int result;

        do {
            printf("Player %d name: ", i + 1);
            result = readInput(players[i].name, sizeof players[i].name);
            if (result < 0)
                return 0;
        } while (result == 0 ||
                 players[i].name[strspn(players[i].name, " \t")] == '\0');
        players[i].energy = initialEnergy;
    }
    return 1;
}

static void changeEnergy(Player *player, int delta)
{
    long long before = player->energy;

    if (delta > 0 && before > LLONG_MAX - delta)
        player->energy = LLONG_MAX;
    else if (delta < 0 && before < LLONG_MIN - delta)
        player->energy = LLONG_MIN;
    else
        player->energy += delta;
    printf("Energy %lld -> %lld\n", before, player->energy);
}

static int takeLecture(Player *player, int gradeList, const SmmObject *lecture)
{
    const char *name = smmObj_name(lecture);
    int cost = smmObj_energy(lecture);
    int credits = smmObj_credit(lecture);
    char input[16];
    SmmObject *record;
    int grade;

    for (int i = 0; i < smmdb_len(gradeList); ++i) {
        const SmmObject *previous = smmdb_getData(gradeList, i);
        if (strcmp(smmObj_name(previous), name) == 0) {
            printf("%s is already on your transcript.\n", name);
            return 1;
        }
    }
    if (player->energy < cost) {
        printf("Not enough energy (%lld/%d).\n", player->energy, cost);
        return 1;
    }

    for (;;) {
        int result;

        printf("%s (%d credits, %d energy). Take [y] or drop [n]: ", name, credits, cost);
        result = readInput(input, sizeof input);
        if (result < 0 || (result > 0 && (strcmp(input, "n") == 0 || strcmp(input, "N") == 0))) {
            printf("Dropped %s.\n", name);
            return 1;
        }
        if (result > 0 && (strcmp(input, "y") == 0 || strcmp(input, "Y") == 0))
            break;
    }

    grade = rand() % (sizeof gradeNames / sizeof gradeNames[0]);
    record = smmObj_create(name, NODE_LECTURE, credits, cost, grade);
    if (record == NULL || smmdb_addTail(gradeList, record) != 0) {
        free(record);
        fprintf(stderr, "Could not record the grade.\n");
        return 0;
    }

    changeEnergy(player, -cost);
    player->credits += credits;
    printf("%s: %s, +%d credits (%lld/%d)\n", name, gradeNames[grade],
           credits, player->credits, GRADUATE_CREDIT);
    return 1;
}

static void printGrades(const Player *player, int gradeList)
{
    double weightedPoints = 0;
    int count = smmdb_len(gradeList);

    printf("%s's transcript\n", player->name);
    if (count == 0) {
        puts("No grades recorded.");
        return;
    }

    for (int i = 0; i < count; ++i) {
        const SmmObject *record = smmdb_getData(gradeList, i);
        int grade = smmObj_grade(record);
        int credits = smmObj_credit(record);

        printf("%s | %d credits | %s\n", smmObj_name(record), credits, gradeNames[grade]);
        weightedPoints += (double)gradePoints[grade] * credits;
    }
    printf("Credits: %lld, GPA: %.2f / 4.30\n", player->credits,
           player->credits > 0 ? weightedPoints / (10.0 * player->credits) : 0.0);
}

static void drawFestivalCard(void)
{
    const SmmObject *card = smmdb_getData(LISTNO_FESTCARD, rand() % smmdb_len(LISTNO_FESTCARD));
    char answer[MAX_CHARNAME];

    printf("Festival mission: %s\nComplete the mission, then press Enter or type your answer: ",
           smmObj_name(card));
    readInput(answer, sizeof answer);
}

static int actionNode(Player *player, int gradeList, const SmmObject *node, int labPosition)
{
    switch (smmObj_type(node)) {
    case NODE_LECTURE:
        return takeLecture(player, gradeList, node);
    case NODE_RESTAURANT:
        changeEnergy(player, smmObj_energy(node));
        break;
    case NODE_EXPERIMENT: {
        const SmmObject *lab = smmdb_getData(LISTNO_NODE, labPosition);

        player->position = labPosition;
        player->experimentTarget = rand() % MAX_DIE + 1;
        printf("Experiment: moved to %s. Roll at least %d to finish.\n",
               smmObj_name(lab), player->experimentTarget);
        break;
    }
    case NODE_FOOD_CHANCE: {
        const SmmObject *card = smmdb_getData(LISTNO_FOODCARD, rand() % smmdb_len(LISTNO_FOODCARD));
        int energy = smmObj_energy(card);

        printf("Food card: %s (%+d energy)\n", smmObj_name(card), energy);
        changeEnergy(player, energy);
        break;
    }
    case NODE_FESTIVAL:
        drawFestivalCard();
        break;
    default:
        break;
    }
    return 1;
}

static int locateLaboratory(int boardSize, int *labPosition)
{
    int hasExperiment = 0;

    *labPosition = -1;
    for (int i = 0; i < boardSize; ++i) {
        const SmmObject *node = smmdb_getData(LISTNO_NODE, i);
        int type = smmObj_type(node);

        if (type == NODE_LABORATORY) {
            *labPosition = i;
            return 1;
        }
        if (type == NODE_EXPERIMENT)
            hasExperiment = 1;
    }
    if (hasExperiment) {
        fprintf(stderr, "%s: an experiment node requires a laboratory node.\n",
                BOARDFILEPATH);
        return 0;
    }
    return 1;
}

static void printStatus(const Player players[], int playerCount, int boardSize)
{
    puts("");
    for (int i = 0; i < playerCount; ++i) {
        const Player *player = &players[i];
        const SmmObject *node = smmdb_getData(LISTNO_NODE, player->position);

        printf("%s [%d/%d] %s | Experiment: %s", player->name,
               player->position + 1, boardSize, smmObj_name(node),
               player->experimentTarget != 0 ? "in progress" : "none");
        if (player->experimentTarget != 0)
            printf(" (target %d)", player->experimentTarget);
        printf(" | Credits %lld/%d | Energy %lld\n",
               player->credits, GRADUATE_CREDIT, player->energy);
    }
}

static int waitForRoll(const Player *player, int gradeList)
{
    char input[16];

    for (;;) {
        int result;

        printf("%s: Enter to roll, g for grades, q to quit: ", player->name);
        result = readInput(input, sizeof input);
        if (result < 0 || (result > 0 && (strcmp(input, "q") == 0 || strcmp(input, "Q") == 0)))
            return 0;
        if (result > 0 && input[0] == '\0')
            return 1;
        if (result > 0 && (strcmp(input, "g") == 0 || strcmp(input, "G") == 0))
            printGrades(player, gradeList);
    }
}

static int playTurns(Player players[], int playerCount, int boardSize, int labPosition)
{
    for (int current = 0; ; current = (current + 1) % playerCount) {
        Player *player = &players[current];
        int gradeList = LISTNO_OFFSET_GRADE + current;
        const SmmObject *node = NULL;
        int die;

        printStatus(players, playerCount, boardSize);
        if (!waitForRoll(player, gradeList))
            return EXIT_SUCCESS;

        die = rand() % MAX_DIE + 1;
        if (player->experimentTarget != 0) {
            const SmmObject *lab = smmdb_getData(LISTNO_NODE, player->position);

            changeEnergy(player, -smmObj_energy(lab));
            printf("%s rolled %d for the experiment (target %d).\n",
                   player->name, die, player->experimentTarget);
            if (die < player->experimentTarget) {
                puts("Experiment failed. Stay at the laboratory.");
                continue;
            }

            player->experimentTarget = 0;
            puts("Experiment succeeded.");
        }

        printf("%s rolled %d.\n", player->name, die);
        for (int step = 0; step < die; ++step) {
            player->position = (player->position + 1) % boardSize;
            node = smmdb_getData(LISTNO_NODE, player->position);
            printf("  [%d/%d] %s\n", player->position + 1, boardSize, smmObj_name(node));
            if (smmObj_type(node) == NODE_HOME)
                changeEnergy(player, smmObj_energy(node));
        }

        if (smmObj_type(node) == NODE_HOME && player->credits >= GRADUATE_CREDIT) {
            printf("%s graduated with %lld credits!\n", player->name, player->credits);
            printGrades(player, gradeList);
            return EXIT_SUCCESS;
        }
        if (!actionNode(player, gradeList, node, labPosition))
            return EXIT_FAILURE;
    }
}

int main(void)
{
    Player *players;
    int playerCount = readPlayerCount();
    int boardSize;
    int labPosition;
    int status = EXIT_FAILURE;

    if (playerCount == 0)
        return EXIT_SUCCESS;
    if ((size_t)playerCount > SIZE_MAX / sizeof *players) {
        fprintf(stderr, "Player count is too large.\n");
        return EXIT_FAILURE;
    }
    players = calloc((size_t)playerCount, sizeof *players);
    if (players == NULL || smmdb_init(LISTNO_OFFSET_GRADE + playerCount) != 0) {
        fprintf(stderr, "Could not allocate space for %d players.\n", playerCount);
        free(players);
        return EXIT_FAILURE;
    }

    boardSize = loadConfig(BOARDFILEPATH, LISTNO_NODE);
    if (boardSize > 0 && locateLaboratory(boardSize, &labPosition) &&
        loadConfig(FOODFILEPATH, LISTNO_FOODCARD) > 0 &&
        loadConfig(FESTFILEPATH, LISTNO_FESTCARD) > 0) {
        const SmmObject *home = smmdb_getData(LISTNO_NODE, 0);

        printf("Loaded %d board spaces, %d food cards, and %d festival cards.\n",
               boardSize, smmdb_len(LISTNO_FOODCARD), smmdb_len(LISTNO_FESTCARD));
        status = EXIT_SUCCESS;
        if (readPlayerNames(players, playerCount, smmObj_energy(home))) {
            srand((unsigned int)time(NULL));
            status = playTurns(players, playerCount, boardSize, labPosition);
        }
    }

    smmdb_destroy();
    free(players);
    return status;
}
