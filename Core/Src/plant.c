/*
 * plant.c
 *
 *  Created on: Oct 16, 2025
 *      Author: DELL
 */

#include "plant.h"

// initalize temp structure
Plant_t tmpPlant = {0};

// plantMenu возможно тоже нахер от сюда
void PlantAddToList(Plant_t *src, Plant_t *list, uint8_t *count)
{
	list[*count] = *src;
	(*count)++;
}

void PlantDeleteFromList(int index, Plant_t *list, uint8_t *count)
{
	for(int i = index; i< *count-1; i++)
		list[i]=list[i+1];
	(*count)--;
}


bool PlantIsVisible(const Plant_t *p){return true;}


bool PlantGetFlag(const Plant_t *p, PlantFlags_t flag)
{
	return (p->flags & flag) !=0;
}

void PlantSetFlag(Plant_t *p, PlantFlags_t flag, bool enable)
{
	if(enable)
		p->flags |= flag;
	else
		p->flags &= ~flag;
}

void PlantSetName(Plant_t *p, const char *name)
{
	if(!p || !name)
		return;

	strncpy(p->name, name, PLANT_NAME_MAX_LEN);
	p->name[PLANT_NAME_MAX_LEN - 1] = '\0';

	if(p->name[0] != '\0')
		p->flags |= PLANT_FLAG_IS_NAMED;
	else
		p->flags &= ~PLANT_FLAG_IS_NAMED;

}

bool PlantIsNamed(const Plant_t*p){return p->flags & PLANT_FLAG_IS_NAMED;}
bool PlantIsActive(const Plant_t *p){return p->flags & PLANT_FLAG_IS_ACTIVE;}

bool PlantIsWorkByTimer(const Plant_t *p){return PlantGetFlag(p, PLANT_FLAG_WORK_BY_TIMER);}
bool PlantIsPHControl(const Plant_t *p){return PlantGetFlag(p, PLANT_FLAG_PH_CONTROL);}









