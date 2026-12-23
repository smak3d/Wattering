/*
 * plant_editor.c
 *
 *  Модуль редактирования растения.
 *  На текущем этапе реализовано редактирование названия.
 */

#include "plant_editor.h"
#include "encoder.h"
#include "I2C_LCD.h"
#include <string.h>

extern uint8_t plantDirty; //флаг чернового экземпляра, определён в menu.c

static bool active = false;
static Plant_t *editPlant = 0;
static uint8_t nameCharIdx = 0;

static void PlantEditor_Draw(void)
{
    static char lastName[17] = {0};
    static uint8_t lastCharIdx = 255; // Invalid index to force initial draw

    // Redraw only if name changed or cursor position changed
    if (strcmp(lastName, editPlant->name) != 0 || lastCharIdx != nameCharIdx)
    {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, "Enter plant name:");

        I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
        I2C_LCD_WriteString(I2C_LCD_1, editPlant->name);

        // Pad with underscores for remaining positions
        for (int i = strlen(editPlant->name); i < 16; i++)
        {
            I2C_LCD_WriteChar(I2C_LCD_1, '_');
        }

        strcpy(lastName, editPlant->name);
        lastCharIdx = nameCharIdx;
    }

    // Set cursor to current character position
    I2C_LCD_SetCursor(I2C_LCD_1, nameCharIdx, 1);
}

static void PlantEditor_EditChar(int delta)
{
    char *name = editPlant->name;

    if (nameCharIdx >= 15)
        nameCharIdx = 15;

    char current = name[nameCharIdx];

    if (current == 0 || current < ' ')
        current = 'A';

    if (delta > 0)
        current = (current == 'Z') ? 'A' : (char)(current + 1);
    else if (delta < 0)
        current = (current == 'Z') ? 'A' : (char)(current - 1);

    name[nameCharIdx] = current;
    name[nameCharIdx + 1] = 0;

    plantDirty = 1;
}

void PlantEditor_Enter(Plant_t *plant)
{
    editPlant = plant;
    active = true;
    nameCharIdx = 0;
    PlantEditor_Draw();
}

bool PlantEditor_IsActive(void)
{
    return active;
}

PlantEditorResult PlantEditor_Handle(int delta, uint8_t buttonPressed, uint8_t longPressed)
{
    if (!active || editPlant == 0)
        return PLANT_EDITOR_DONE;

    char *name = editPlant->name;

    if (longPressed)
    {
        active = false;
        plantDirty = 1;
        return PLANT_EDITOR_DONE;
    }

    if (delta != 0)
    {
        PlantEditor_EditChar(delta);
        PlantEditor_Draw();
        EncoderResetState();
        return PLANT_EDITOR_ACTIVE;
    }

    if (buttonPressed)
    {
        EncoderResetState();
        bool isEmpty = (name[0] == '\0');

        if (name[nameCharIdx] == ' ' || isEmpty)
        {
            active = false;
            if (!isEmpty)
                plantDirty = 1;
            return PLANT_EDITOR_DONE;
        }
        else if (nameCharIdx < 15)
        {
            nameCharIdx++;
            PlantEditor_Draw();
            return PLANT_EDITOR_ACTIVE;
        }
        else
        {
            active = false;
            plantDirty = 1;
            return PLANT_EDITOR_DONE;
        }
    }

    return PLANT_EDITOR_ACTIVE;
}
