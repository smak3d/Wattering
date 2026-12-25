#include "plant_editor.h"
#include "encoder.h"
#include "I2C_LCD.h"
#include <string.h>
#include <stddef.h>
#include <stdio.h>

/* ---------- Internal: parameter catalog (was in menu.c/menu.h) ---------- */

typedef enum {
	TYPE_NONE,
	TYPE_BOOL,
	TYPE_UINT8,
	TYPE_UINT16,
	TYPE_FLOAT,
	TYPE_STRING
} ItemType;

typedef enum {
    PLANT_SETTINGS_NAME,
    PLANT_SETTINGS_ID,
    PLANT_SETTINGS_ACTIVE,

    PLANT_SETTINGS_WATERING_MODE,
    PLANT_SETTINGS_WATERING_DURATION,
    PLANT_SETTINGS_WATERING_FREQUENCY,

    PLANT_SETTINGS_DAYLIGHT_CONTROL,

    PLANT_SETTINGS_TEMPERATURE_CONTROL,

	PLANT_SETTINGS_GIDROPONIC_MODE,

    PLANT_SETTINGS_TARGET_PH,

    PLANT_SETTINGS_EC_CONTROL,

    PLANT_SETTINGS_AERATION_CONTROL,

    PLANT_SETTINGS_WATERLEVEL_CONTROL,
    PLANT_SETTINGS_AUTO_REFILL,

    PLANT_SETTINGS_SOLUTION_TEMPERATURE,

    PLANT_SETTINGS_UV_STERILIZATION,

    PLANT_SETTINGS_UNINTERRUPTABLE_SUPPLY,

    PLANT_SETTINGS_BACK
} PlantSettings;

typedef struct{
	PlantSettings id;
	const char *label;

	bool (*isVisible)(const Plant_t *plant);

	ItemType type;  //DataType
	size_t offset;	//offset in Plant_t

	float minVal;
	float maxVal;
	float step;

} PlantMenuItem;

#define ITEM_BOOL(id, txt, vis, flag) \
	{id, txt, vis, TYPE_BOOL, (size_t)(flag), 0, 0, 0}
#define ITEM_U8(id, txt, vis, field, min, max, step) \
	{id, txt, vis, TYPE_UINT8, offsetof(Plant_t, field), min, max, step}
#define ITEM_U16(id, txt, vis, field, min, max, step) \
	{id, txt, vis, TYPE_UINT16, offsetof(Plant_t, field), min, max, step}
#define ITEM_FLOAT(id, txt, vis, field, min, max, step) \
	{id, txt, vis, TYPE_FLOAT, offsetof(Plant_t, field), min, max, step}

static bool IsTimerMode(const Plant_t *p);

static const PlantMenuItem plantMenu[] = {
    // Имя - особый случай, редактируется посимвольно в plant_editor
    {PLANT_SETTINGS_NAME, "Name:", PlantIsVisible, TYPE_STRING, offsetof(Plant_t, name), 0, 0, 0},

    // Булевы значения - теперь одной строкой! (хранятся в Plant_t.flags)
    ITEM_BOOL(PLANT_SETTINGS_ACTIVE, "Active:", PlantIsVisible, PLANT_FLAG_IS_ACTIVE),
    ITEM_BOOL(PLANT_SETTINGS_WATERING_MODE, "Watering Mode:", PlantIsVisible, (PlantFlags_t)0),

    // Числа - указываем лимиты прямо здесь
    ITEM_U16(PLANT_SETTINGS_WATERING_DURATION, "Duration:", PlantIsVisible, wateringDuration, 0, 65535, 10),
    ITEM_U8(PLANT_SETTINGS_WATERING_FREQUENCY, "Freq:", IsTimerMode, wateringFrequency, 0, 255, 1),

    // Float
    ITEM_FLOAT(PLANT_SETTINGS_TARGET_PH, "Target pH:", PlantIsPHControl, targetPH, 4.0, 9.0, 0.1),

    // Кнопка выхода (без данных)
    {PLANT_SETTINGS_BACK, "Back", PlantIsVisible, TYPE_NONE, 0, 0, 0, 0}
};

static const uint8_t plantMenuSize = sizeof(plantMenu)/sizeof(plantMenu[0]);

static bool IsTimerMode(const Plant_t *p) {
    return Plant_GetWateringMode(p) == WATERING_MODE_TIMER;
}

static int getVisibleCount(const Plant_t *p) {
    int count = 0;
    for (uint8_t i = 0; i < plantMenuSize; i++) {
        if (plantMenu[i].isVisible(p)) count++;
    }
    return count;
}

static int getVisibleIndex(const Plant_t *p, int targetIdx) {
    int vis = 0;
    for (uint8_t i = 0; i < plantMenuSize; i++) {
        if (plantMenu[i].isVisible(p)) {
            if (vis == targetIdx) return (int)i;
            vis++;
        }
    }
    return -1;
}

static void changeValue(const PlantMenuItem *item, Plant_t *p, int delta)
{
	void *ptr = (uint8_t*)p + item->offset;

	if(item->type == TYPE_BOOL)
	{
		if (item->id == PLANT_SETTINGS_WATERING_MODE)
		{
			WateringMode_t m = Plant_GetWateringMode(p);
			Plant_SetWateringMode(p, (m == WATERING_MODE_TIMER) ? WATERING_MODE_MOISTURE : WATERING_MODE_TIMER);
		}
		else
		{
			PlantFlags_t flag = (PlantFlags_t)item->offset;
			PlantSetFlag(p, flag, !PlantGetFlag(p, flag));
		}
	}
	else if(item->type == TYPE_UINT8)
	{
		int val = *(uint8_t*)ptr +(delta *(int)item->step);
		if (val < (int)item->minVal) val = (int)item->minVal;
		if (val > (int)item->maxVal) val = (int)item->maxVal;
		*(uint8_t*)ptr = (uint8_t)val;
	}
	else if(item->type == TYPE_UINT16)
	{
		int val = *(uint16_t*)ptr +(delta *(int)item->step);
		if (val < (int)item->minVal) val = (int)item->minVal;
		if (val > (int)item->maxVal) val = (int)item->maxVal;
		*(uint16_t*)ptr = (uint16_t)val;
	}
	else if(item->type == TYPE_FLOAT)
	{
		float val = *(float*)ptr + (delta * item->step);
		if(val < item->minVal)val = item->minVal;
		if(val > item->maxVal)val = item->maxVal;
		*(float*)ptr = val;
	}
}

/* ---------- Editor state ---------- */

typedef enum {
	EDIT_STATE_NAVIGATE,
	EDIT_STATE_EDIT_VALUE,
	EDIT_STATE_EDIT_NAME
} EditState;

static bool active = false;
static Plant_t *editPlant = 0;
static EditState state = EDIT_STATE_NAVIGATE;
static uint8_t visibleIdx = 0;
static bool inValueEdit = false;
static uint8_t plantDirty = 0;

// Последний редактируемый индекс символа: name[PLANT_NAME_MAX_LEN-1]
// всегда хранит завершающий '\0', поэтому редактируем только 0..(MAX-2).
#define NAME_LAST_EDIT_IDX (PLANT_NAME_MAX_LEN - 2)

static uint8_t nameCharIdx = 0;

// Кэш отрисовки вынесен на уровень файла, чтобы его можно было
// инвалидировать при входе в редактор (иначе повторное открытие
// того же имени без изменения курсора не перерисовывало бы LCD).
static char lastName[PLANT_NAME_MAX_LEN + 1] = {0};
static uint8_t lastCharIdx = 255; // Invalid index to force initial draw

static void PlantEditor_DrawName(void)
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
        current = (current == 'A') ? 'Z' : (char)(current - 1);

    name[nameCharIdx] = current;
    // nameCharIdx <= NAME_LAST_EDIT_IDX, поэтому nameCharIdx+1 <= MAX-1 — в границах
    name[nameCharIdx + 1] = '\0';

    plantDirty = 1;
}

/* ---------- Public API ---------- */

void PlantEditor_Enter(Plant_t *plant)
{
    // Защита от нулевого указателя: Draw/EditChar разыменовывают editPlant
    if (!plant)
        return;

    editPlant = plant;
    active = true;
    state = EDIT_STATE_NAVIGATE;
    visibleIdx = 0;
    inValueEdit = false;
    nameCharIdx = 0;
    // Инвалидация кэша: принудительная полная перерисовка при каждом входе,
    // независимо от предыдущего состояния LCD
    lastName[0] = '\0';
    lastCharIdx = 255;
}

bool PlantEditor_IsActive(void)
{
    return active;
}

bool PlantEditor_IsDirty(void)
{
    return plantDirty;
}

void PlantEditor_ClearDirty(void)
{
    plantDirty = 0;
}

const char *PlantEditor_GetLabel(void)
{
    if (!editPlant)
        return "";

    int arrIdx = getVisibleIndex(editPlant, (int)visibleIdx);
    if (arrIdx < 0)
        return "";

    return plantMenu[arrIdx].label;
}

#define VALUE_BUF_SIZE 16

static char valueBuf[VALUE_BUF_SIZE];

const char *PlantEditor_GetValue(void)
{
    if (!editPlant)
        return "--";

    int arrIdx = getVisibleIndex(editPlant, (int)visibleIdx);
    if (arrIdx < 0)
        return "--";

    const PlantMenuItem *item = &plantMenu[arrIdx];
    void *ptr = (uint8_t*)editPlant + item->offset;

    switch (item->type)
    {
    case TYPE_BOOL:
    {
        if (item->id == PLANT_SETTINGS_WATERING_MODE)
            return Plant_GetWateringMode(editPlant) == WATERING_MODE_TIMER ? "Timer" : "Moisture";
        PlantFlags_t flag = (PlantFlags_t)item->offset;
        return PlantGetFlag(editPlant, flag) ? "ON" : "OFF";
    }
    case TYPE_UINT8:
    {
        uint8_t val = *(uint8_t*)ptr;
        if (item->id == PLANT_SETTINGS_WATERING_FREQUENCY)
            snprintf(valueBuf, VALUE_BUF_SIZE, "%u h", (unsigned)val);
        else
            snprintf(valueBuf, VALUE_BUF_SIZE, "%u", (unsigned)val);
        return valueBuf;
    }
    case TYPE_UINT16:
    {
        uint16_t val = *(uint16_t*)ptr;
        if (item->id == PLANT_SETTINGS_WATERING_DURATION)
            snprintf(valueBuf, VALUE_BUF_SIZE, "%u sec", (unsigned)val);
        else
            snprintf(valueBuf, VALUE_BUF_SIZE, "%u", (unsigned)val);
        return valueBuf;
    }
    case TYPE_FLOAT:
    {
        float val = *(float*)ptr;
        snprintf(valueBuf, VALUE_BUF_SIZE, "%.1f", val);
        return valueBuf;
    }
    case TYPE_STRING:
    {
        return editPlant->name[0] != '\0' ? editPlant->name : "--";
    }
    default:
        return "--";
    }
}

bool PlantEditor_IsValueEditing(void)
{
    return inValueEdit;
}

PlantEditorResult PlantEditor_Handle(int delta, uint8_t buttonPressed, uint8_t longPressed)
{
    if (!active || editPlant == 0)
        return PLANT_EDITOR_DONE;

    /* --- Name editing sub-mode --- */
    if (state == EDIT_STATE_EDIT_NAME)
    {
        char *name = editPlant->name;

        if (longPressed)
        {
            state = EDIT_STATE_NAVIGATE;
            active = false;
            plantDirty = 1;
            EncoderResetState();
            return PLANT_EDITOR_DONE;
        }

        if (delta != 0)
        {
            PlantEditor_EditChar(delta);
            PlantEditor_DrawName();
            EncoderResetState();
            return PLANT_EDITOR_ACTIVE;
        }

        if (buttonPressed)
        {
            EncoderResetState();
            bool isEmpty = (name[0] == '\0');

            if (isEmpty || nameCharIdx >= NAME_LAST_EDIT_IDX)
            {
                state = EDIT_STATE_NAVIGATE;
                active = false;
                if (!isEmpty)
                    plantDirty = 1;
                return PLANT_EDITOR_DONE;
            }
            else
            {
                nameCharIdx++;
                PlantEditor_DrawName();
                return PLANT_EDITOR_ACTIVE;
            }
        }

        return PLANT_EDITOR_ACTIVE;
    }

    /* --- Parameter navigation / value editing --- */
    if (longPressed)
    {
        if (inValueEdit)
        {
            inValueEdit = false;
            plantDirty = 1;
            EncoderResetState();
            return PLANT_EDITOR_ACTIVE;
        }

        active = false;
        EncoderResetState();
        return PLANT_EDITOR_DONE;
    }

    int arrIdx = getVisibleIndex(editPlant, (int)visibleIdx);
    const PlantMenuItem *item = &plantMenu[arrIdx];

    if (delta != 0)
    {
        if (inValueEdit)
        {
            changeValue(item, editPlant, delta);
            plantDirty = 1;
        }
        else
        {
            int visCount = getVisibleCount(editPlant);
            visibleIdx = (uint8_t)((visibleIdx + delta + visCount) % visCount);
        }
        EncoderResetState();
        return PLANT_EDITOR_ACTIVE;
    }

    if (buttonPressed)
    {
        EncoderResetState();

        if (inValueEdit)
        {
            inValueEdit = false;
            plantDirty = 1;
            return PLANT_EDITOR_ACTIVE;
        }

        switch(item->type)
        {
        case TYPE_BOOL:
            changeValue(item, editPlant, 1);
            plantDirty = 1;
            return PLANT_EDITOR_ACTIVE;
        case TYPE_UINT8:
        case TYPE_UINT16:
        case TYPE_FLOAT:
            inValueEdit = true;
            return PLANT_EDITOR_ACTIVE;
        case TYPE_STRING:
            state = EDIT_STATE_EDIT_NAME;
            nameCharIdx = 0;
            lastName[0] = '\0';
            lastCharIdx = 255;
            PlantEditor_DrawName();
            return PLANT_EDITOR_ACTIVE;
        case TYPE_NONE:
            active = false;
            return PLANT_EDITOR_DONE;
        }
    }

    return PLANT_EDITOR_ACTIVE;
}
