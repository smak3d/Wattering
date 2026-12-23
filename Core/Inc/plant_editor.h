/*
 * plant_editor.h
 *
 *  Модуль редактирования растения.
 *  На текущем этапе реализовано редактирование названия.
 */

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

#endif /* INC_PLANT_EDITOR_H_ */
