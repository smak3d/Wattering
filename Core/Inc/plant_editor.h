#ifndef INC_PLANT_EDITOR_H_
#define INC_PLANT_EDITOR_H_

#include "plant.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum{
	PLANT_EDITOR_ACTIVE,
	PLANT_EDITOR_DONE
}PlantEditorResult;

/* Войти в редактор растения. isNew — растение только что добавлено в
 * PlantStore (создание нового); при Discard такая запись удаляется из Store. */
void PlantEditor_Enter(Plant_t *plant, bool isNew);
bool PlantEditor_IsActive(void);
PlantEditorResult PlantEditor_Handle(int delta, uint8_t buttonPressed, uint8_t longPressed);
const char *PlantEditor_GetLabel(void);
const char *PlantEditor_GetValue(void);
bool PlantEditor_IsValueEditing(void);
int8_t PlantEditor_WateringTimeSegment(void);
bool PlantEditor_IsDirty(void);
void PlantEditor_ClearDirty(void);

/* Признак отложенного действия, которое будет применено только при Commit
 * (например, пуск насоса "Теперь"), и не отражён в PlantEditor_IsDirty(). */
bool PlantEditor_HasPendingAction(void);

/* Применить рабочую копию, записать в PlantStore и применить к системе (Save). */
bool PlantEditor_Commit(void);

/* Отменить все изменения сессии: отбросить рабочую копию, сбросить отложенные
 * действия (Now / подтверждённый In), закрыть редактор.
 * PlantStore не изменяется, PlantStore_SavePlant/Save не вызываются,
 * расписание и насос/клапаны не применяются. */
void PlantEditor_Discard(void);

#endif /* INC_PLANT_EDITOR_H_ */
