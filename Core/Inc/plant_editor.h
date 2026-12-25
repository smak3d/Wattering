#ifndef INC_PLANT_EDITOR_H_
#define INC_PLANT_EDITOR_H_

#include "plant.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum{
	PLANT_EDITOR_ACTIVE,
	PLANT_EDITOR_DONE
}PlantEditorResult;

void PlantEditor_Enter(Plant_t *plant);
bool PlantEditor_IsActive(void);
PlantEditorResult PlantEditor_Handle(int delta, uint8_t buttonPressed, uint8_t longPressed);
const char *PlantEditor_GetLabel(void);
const char *PlantEditor_GetValue(void);
bool PlantEditor_IsValueEditing(void);
int8_t PlantEditor_WateringTimeSegment(void);
bool PlantEditor_IsDirty(void);
void PlantEditor_ClearDirty(void);

/* Применить рабочую копию, записать в PlantStore и применить к системе (Save). */
bool PlantEditor_Commit(void);

#endif /* INC_PLANT_EDITOR_H_ */
