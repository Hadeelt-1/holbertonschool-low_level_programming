#ifndef HASH_TABLES_H
#define HASH_TABLES_H

#include <stdlib.h>

/**
 * struct hash_node_s - node of a hash table
 * @key: the key, unique in the hash table
 * @value: the value of the key
 * @next: points to the next node
 *
 * Description: node of a linked list in the hash table
 */
typedef struct hash_node_s
{
	char *key;
	char *value;
	struct hash_node_s *next;
} hash_node_t;

/**
 * struct hash_table_s - hash table
 * @size: size of the array
 * @array: array of pointers to the first node of each list
 *
 * Description: hash table using chaining
 */
typedef struct hash_table_s
{
	unsigned long int size;
	hash_node_t **array;
} hash_table_t;

hash_table_t *hash_table_create(unsigned long int size);
unsigned long int hash_djb2(const unsigned char *str);
unsigned long int key_index(const unsigned char *key, unsigned long int size);
int hash_table_set(hash_table_t *ht, const char *key, const char *value);
char *hash_table_get(const hash_table_t *ht, const char *key);
void hash_table_print(const hash_table_t *ht);
void hash_table_delete(hash_table_t *ht);


/**
 * struct shash_node_s - node of a sorted hash table
 * @key: the key, unique in the hash table
 * @value: the value of the key
 * @next: points to the next node in the list
 * @sprev: points to the previous node in the sorted list
 * @snext: points to the next node in the sorted list
 *
 * Description: node of a sorted hash table
 */
typedef struct shash_node_s
{
	char *key;
	char *value;
	struct shash_node_s *next;
	struct shash_node_s *sprev;
	struct shash_node_s *snext;
} shash_node_t;

/**
 * struct shash_table_s - sorted hash table
 * @size: size of the array
 * @array: array of pointers to the first node of each list
 * @shead: first node of the sorted list
 * @stail: last node of the sorted list
 *
 * Description: sorted hash table using chaining
 */
typedef struct shash_table_s
{
	unsigned long int size;
	shash_node_t **array;
	shash_node_t *shead;
	shash_node_t *stail;
} shash_table_t;

shash_table_t *shash_table_create(unsigned long int size);
int shash_table_set(shash_table_t *ht, const char *key, const char *value);
char *shash_table_get(const shash_table_t *ht, const char *key);
void shash_table_print(const shash_table_t *ht);
void shash_table_print_rev(const shash_table_t *ht);
void shash_table_delete(shash_table_t *ht);
#endif /* HASH_TABLES_H */
