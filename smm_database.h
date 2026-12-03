#ifndef smm_database_h
#define smm_database_h

#define LISTNO_NODE             0
#define LISTNO_FOODCARD         1
#define LISTNO_FESTCARD         2
#define LISTNO_OFFSET_GRADE     3

int smmdb_init(int listCount);
void smmdb_destroy(void);

/* A successful add transfers ownership. Retrieved objects are borrowed. */
int smmdb_addTail(int list, void *object);
int smmdb_deleteData(int list, int index);
int smmdb_len(int list);
void *smmdb_getData(int list, int index);

#endif
