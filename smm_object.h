#ifndef smm_object_h
#define smm_object_h

typedef enum {
    NODE_LECTURE,
    NODE_RESTAURANT,
    NODE_LABORATORY,
    NODE_HOME,
    NODE_EXPERIMENT,
    NODE_FOOD_CHANCE,
    NODE_FESTIVAL
} NodeType;

typedef struct SmmObject SmmObject;

SmmObject *smmObj_create(const char *name, int type, int credit, int energy, int grade);
const char *smmObj_name(const SmmObject *object);
int smmObj_type(const SmmObject *object);
int smmObj_credit(const SmmObject *object);
int smmObj_energy(const SmmObject *object);
int smmObj_grade(const SmmObject *object);

#endif
