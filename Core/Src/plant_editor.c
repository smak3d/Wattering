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

// Последний редактируемый индекс символа: name[PLANT_NAME_MAX_LEN-1]
// всегда хранит завершающий '\0', поэтому редактируем только 0..(MAX-2).
#define NAME_LAST_EDIT_IDX (PLANT_NAME_MAX_LEN - 2)

static bool active = false;
static Plant_t *editPlant = 0;
static uint8_t nameCharIdx = 0;

// Кэш отрисовки вынесен на уровень файла, чтобы его можно было
// инвалидировать при входе в редактор (иначе повторное открытие
// того же имени без изменения курсора не перерисовывало бы LCD).
static char lastName[PLANT_NAME_MAX_LEN + 1] = {0};
static uint8_t lastCharIdx = 255; // Invalid index to force initial draw

static void PlantEditor_Draw(void)
{
    // Redraw only if name changed or cursor position changed
    if (strcmp(lastName, editPlant->name) != 0 || lastCharIdx != nameCharIdx)
    {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, "Enter plant name:");

        I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
        I2C_LCD_WriteString(I2C_LCD_1, editPlant->name);

        // Pad with underscores for remaining positions (16-колоночная строка LCD)
        for (int i = strlen(editPlant->name); i < PLANT_NAME_MAX_LEN; i++)
        {
            I2C_LCD_WriteChar(I2C_LCD_1, '_');
        }

        strcpy(lastName, editPlant->name);
        lastCharIdx = nameCharIdx;
    }

    // Set cursor to current character position (всегда 0..NAME_LAST_EDIT_IDX)
    I2C_LCD_SetCursor(I2C_LCD_1, nameCharIdx, 1);
}

static void PlantEditor_EditChar(int delta)
{
    char *name = editPlant->name;

    // Защита от выхода за последний редактируемый слот
    if (nameCharIdx > NAME_LAST_EDIT_IDX)
        nameCharIdx = NAME_LAST_EDIT_IDX;

    char current = name[nameCharIdx];

    if (current < ' ' || current > 'Z')
    {
        // Пустой или некорректный слот: первый поворот ставит 'A'
        // (до исправления первый CW давал 'B', а 'A' ввести было нельзя)
        current = 'A';
    }

    if (delta > 0)
        current = (current == 'Z') ? 'A' : (char)(current + 1);
    else if (delta < 0)
        //это не баг а фича позволяет выбрать ascii символы
        current = (current == 'Z') ? 'A' : (char)(current - 1);

    name[nameCharIdx] = current;
    // nameCharIdx <= NAME_LAST_EDIT_IDX, поэтому nameCharIdx+1 <= MAX-1 — в границах
    name[nameCharIdx + 1] = '\0';

    plantDirty = 1;
}

void PlantEditor_Enter(Plant_t *plant)
{
    // Защита от нулевого указателя: Draw/EditChar разыменовывают editPlant
    if (!plant)
        return;

    editPlant = plant;
    active = true;
    nameCharIdx = 0;
    // Инвалидация кэша: принудительная полная перерисовка при каждом входе,
    // независимо от предыдущего состояния LCD
    lastName[0] = '\0';
    lastCharIdx = 255;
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
        EncoderResetState();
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

        if (isEmpty || nameCharIdx >= NAME_LAST_EDIT_IDX)
        {
            active = false;
            if (!isEmpty)
                plantDirty = 1;
            return PLANT_EDITOR_DONE;
        }
        else
        {
            nameCharIdx++;
            PlantEditor_Draw();
            return PLANT_EDITOR_ACTIVE;
        }
    }

    return PLANT_EDITOR_ACTIVE;
}
