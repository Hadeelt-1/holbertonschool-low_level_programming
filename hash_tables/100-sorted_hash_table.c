#include <stdio.h>
#include <string.h>
#include "hash_tables.h"

/**
 * shash_table_create - creates a sorted hash table
 * @size: size of the array
 * Return: pointer to the table, or NULL
 */
shash_table_t *shash_table_create(unsigned long int size)
{
	shash_table_t *ht;

	ht = malloc(sizeof(shash_table_t));
	if (ht == NULL)
		return (NULL);
	ht->size = size;
	ht->shead = NULL;
	ht->stail = NULL;
	ht->array = calloc(size, sizeof(shash_node_t *));
	if (ht->array == NULL)
	{
		free(ht);
		return (NULL);
	}
	return (ht);
}

/**
 * sorted_insert - inserts a node in the sorted list by key
 * @ht: the sorted hash table
 * @node: the node to insert
 */
void sorted_insert(shash_table_t *ht, shash_node_t *node)
{
	shash_node_t *cur = ht->shead;

	while (cur != NULL && strcmp(cur->key, node->key) < 0)
		cur = cur->snext;
	node->snext = cur;
	if (cur == NULL)
	{
		node->sprev = ht->stail;
		if (ht->stail != NULL)
			ht->stail->snext = node;
		else
			ht->shead = node;
		ht->stail = node;
		return;
	}
	node->sprev = cur->sprev;
	if (cur->sprev != NULL)
		cur->sprev->snext = node;
	else
		ht->shead = node;
	cur->sprev = node;
}

/**
 * shash_table_set - adds or updates an element in the sorted hash table
 * @ht: the sorted hash table
 * @key: the key, can not be empty
 * @value: the value of the key
 * Return: 1 if it succeeded, 0 otherwise
 */
int shash_table_set(shash_table_t *ht, const char *key, const char *value)
{
	unsigned long int index;
	shash_node_t *node;
	char *new_value;

	if (ht == NULL || key == NULL || *key == '\0' || value == NULL)
		return (0);
	new_value = strdup(value);
	if (new_value == NULL)
		return (0);
	index = key_index((const unsigned char *)key, ht->size);
	for (node = ht->array[index]; node != NULL; node = node->next)
	{
		if (strcmp(node->key, key) == 0)
		{
			free(node->value);
			node->value = new_value;
			return (1);
		}
	}
	node = malloc(sizeof(shash_node_t));
	if (node == NULL)
	{
		free(new_value);
		return (0);
	}
	node->key = strdup(key);
	if (node->key == NULL)
	{
		free(new_value);
		free(node);
		return (0);
	}
	node->value = new_value;
	node->next = ht->array[index];
	ht->array[index] = node;
	sorted_insert(ht, node);
	return (1);
}

/**
 * shash_table_get - retrieves the value of a key
 * @ht: the sorted hash table
 * @key: the key to look for
 * Return: the value, or NULL if key couldn't be found
 */
char *shash_table_get(const shash_table_t *ht, const char *key)
{
	unsigned long int index;
	shash_node_t *node;

	if (ht == NULL || key == NULL || *key == '\0')
		return (NULL);
	index = key_index((const unsigned char *)key, ht->size);
	for (node = ht->array[index]; node != NULL; node = node->next)
	{
		if (strcmp(node->key, key) == 0)
			return (node->value);
	}
	return (NULL);
}

/**
 * shash_table_print - prints a sorted hash table in order
 * @ht: the sorted hash table
 */
void shash_table_print(const shash_table_t *ht)
{
	shash_node_t *node;
	char *sep = "";

	if (ht == NULL)
		return;
	printf("{");
	for (node = ht->shead; node != NULL; node = node->snext)
	{
		printf("%s'%s': '%s'", sep, node->key, node->value);
		sep = ", ";
	}
	printf("}\n");
}

/**
 * shash_table_print_rev - prints a sorted hash table in reverse order
 * @ht: the sorted hash table
 */
void shash_table_print_rev(const shash_table_t *ht)
{
	shash_node_t *node;
	char *sep = "";

	if (ht == NULL)
		return;
	printf("{");
	for (node = ht->stail; node != NULL; node = node->sprev)
	{
		printf("%s'%s': '%s'", sep, node->key, node->value);
		sep = ", ";
	}
	printf("}\n");
}

/**
 * shash_table_delete - deletes a sorted hash table
 * @ht: the sorted hash table
 */
void shash_table_delete(shash_table_t *ht)
{
	shash_node_t *node, *tmp;

	if (ht == NULL)
		return;
	node = ht->shead;
	while (node != NULL)
	{
		tmp = node->snext;
		free(node->key);
		free(node->value);
		free(node);
		node = tmp;
	}
	free(ht->array);
	free(ht);
}
