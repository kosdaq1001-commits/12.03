#include <stdlib.h>
#include <string.h>
#include "smm_common.h"

typedef struct SmmObject {
    char name[MAX_CHARNAME];
    int type;
    int credit;
    int energy;
    int grade;
} SmmObject;

SmmObject *smmObj_create(const char *name, int type, int credit, int energy, int grade)
{
    size_t length = strlen(name);
    SmmObject *object;

    if (length >= MAX_CHARNAME)
        return NULL;
    object = malloc(sizeof *object);
    if (object != NULL) {
        memcpy(object->name, name, length + 1);
        object->type = type;
        object->credit = credit;
        object->energy = energy;
        object->grade = grade;
    }
    return object;
}

const char *smmObj_name(const SmmObject *object) { return object->name; }
int smmObj_type(const SmmObject *object) { return object->type; }
int smmObj_credit(const SmmObject *object) { return object->credit; }
int smmObj_energy(const SmmObject *object) { return object->energy; }
int smmObj_grade(const SmmObject *object) { return object->grade; }
