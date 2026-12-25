#include "plant_editor.h"
#include "encoder.h"
#include "I2C_LCD.h"
#include "plant_store.h"
#include "watering.h"
#include "ds1302.h"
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
	TYPE_STRING,
	TYPE_WATERING
} ItemType;

typedef enum {
    PLANT_SETTINGS_NAME,
    PLANT_SETTINGS_ID,
    PLANT_SETTINGS_ACTIVE,

    PLANT_SETTINGS_WATERING_MODE,
    PLANT_SETTINGS_WATERING_DURATION,
    PLANT_SETTINGS_WATERING_FREQUENCY,
    PLANT_SETTINGS_WATERING,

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
    ITEM_U16(PLANT_SETTINGS_WATERING_DURATION, "Duration:", PlantIsVisible, wateringDuration, 0, 600, 10),
    ITEM_U8(PLANT_SETTINGS_WATERING_FREQUENCY, "Freq:", IsTimerMode, wateringFrequency, 0, 255, 1),
    {PLANT_SETTINGS_WATERING, "Watering?", IsTimerMode, TYPE_WATERING, 0, 0, 0, 0},

    // Float
    ITEM_FLOAT(PLANT_SETTINGS_TARGET_PH, "Target pH:", PlantIsPHControl, targetPH, 4.0, 9.0, 0.1),

    // Кнопка выхода (без данных)
    {PLANT_SETTINGS_BACK, "Exit", PlantIsVisible, TYPE_NONE, 0, 0, 0, 0}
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
static Plant_t *editPlant = 0;   /* исходный экземпляр в PlantStore (цель сохранения) */
static bool isNewPlant = false;  /* признак только что созданного (добавленного в Store) растения */
static Plant_t workPlant;        /* рабочая копия, все правки идут только в неё */
static Plant_t origPlant;        /* снимок состояния на входе: dirty-сенсор и источник revert */
static EditState state = EDIT_STATE_NAVIGATE;
static uint8_t visibleIdx = 0;
static bool inValueEdit = false;

// Последний редактируемый индекс символа: name[PLANT_NAME_MAX_LEN-1]
// всегда хранит завершающий '\0', поэтому редактируем только 0..(MAX-2).
#define NAME_LAST_EDIT_IDX (PLANT_NAME_MAX_LEN - 2)

static uint8_t nameCharIdx = 0;

/* ---------- Watering? sub-editor (TIMER mode) ---------- */

typedef enum {
	WT_IDLE,    /* навигация по списку, Watering? не активирован */
	WT_NAV,     /* выбор Now / In */
	WT_EDIT_HOUR,  /* редактирование часа */
	WT_EDIT_MIN    /* редактирование минуты */
} WateringEditState;

static uint8_t s_wtOption = 0;         /* 0 = Now, 1 = In */
static WateringEditState s_wtState = WT_IDLE;
static uint8_t s_wtHour = 0;
static uint8_t s_wtMin = 0;
/* Сеансовый признак: пользователь подтвердил In в текущем открытии Watering?.
 * Не сохраняется во Flash и не заменяет persistent wateringTimerInitialized. */
static bool s_wtInSet = false;
/* Сеансовый признак: пользователь выбрал Now. Насос запускается только при Save. */
static bool s_wtNowPending = false;

static void epoch_to_hm(uint32_t epoch, uint8_t *hour, uint8_t *min)
{
	uint32_t tod = epoch % 86400UL;
	*hour = (uint8_t)(tod / 3600UL);
	*min = (uint8_t)((tod % 3600UL) / 60UL);
}

static int plant_index_of(const Plant_t *p)
{
	uint8_t count = PlantStore_GetCount();
	for (uint8_t i = 0; i < count; i++)
		if (PlantStore_Get(i) == p)
			return (int)i;
	return -1;
}

static void wt_init_time_from_work_or_rtc(void)
{
	int idx = plant_index_of(editPlant);
	if (idx < 0)
	{
		/* Указатель не принадлежит PlantStore: берём текущее RTC. */
		DateTime_t now;
		DS1302_GetTime(&now);
		s_wtHour = now.hour;
		s_wtMin = now.min;
		return;
	}
	/* Берём время из рабочей копии, а не повторно из PlantStore. */
	if (workPlant.wateringTimerInitialized)
		epoch_to_hm(workPlant.wateringStartTime, &s_wtHour, &s_wtMin);
	else
	{
		DateTime_t now;
		DS1302_GetTime(&now);
		s_wtHour = now.hour;
		s_wtMin = now.min;
	}
}

static void wt_confirm_time(void)
{
	uint32_t epoch = Watering_ComputeEpochToday(s_wtHour, s_wtMin);
	if (epoch == 0)
		return; /* RTC некорректен */
	/* Запись только в рабочую копию. PlantStore и działющий таймер не трогаем. */
	workPlant.wateringStartTime = epoch;
	workPlant.wateringTimerInitialized = 1;
	s_wtInSet = true;
	s_wtState = WT_IDLE;
}

static const char *wt_get_value(void)
{
	static char buf[17];
	/* Отображаем только локальные s_wtHour/s_wtMin. Сохранённое время
	 * загружается только при входе в редактирование In, а не при каждой
	 * перерисовке, иначе локальные правки затираются. */
	const char *nowPart = (s_wtOption == 0) ? ">Now" : " Now";
	const char *inPart = (s_wtOption == 1) ? ">In" : " In";
	snprintf(buf, sizeof(buf), "%s %s %02d:%02d", nowPart, inPart, s_wtHour, s_wtMin);
	return buf;
}

static PlantEditorResult wt_handle(int delta, uint8_t buttonPressed, uint8_t longPressed)
{
	/* Долгое нажатие: отмена и обычный выход из PlantEditor без полива
	 * и без изменения точки расписания. */
	if (longPressed)
	{
		active = false;
		s_wtState = WT_IDLE;
		EncoderResetState();
		return PLANT_EDITOR_DONE;
	}

	if (s_wtState == WT_IDLE)
	{
		/* Навигация: листаем список, настройку полива не активируем.
		 * Можно пройти мимо Watering? и дойти до Back. */
		if (delta != 0)
		{
			int visCount = getVisibleCount(&workPlant);
			visibleIdx = (uint8_t)((visibleIdx + delta + visCount) % visCount);
			EncoderResetState();
			return PLANT_EDITOR_ACTIVE;
		}
		if (buttonPressed)
		{
			s_wtState = WT_NAV;
			EncoderResetState();
			return PLANT_EDITOR_ACTIVE;
		}
		return PLANT_EDITOR_ACTIVE;
	}

	if (delta != 0)
	{
		if (s_wtState == WT_NAV)
			s_wtOption = (s_wtOption + 1U) & 1U;
		else if (s_wtState == WT_EDIT_HOUR)
		{
			int h = (int)s_wtHour + delta;
			if (h < 0) h = 23;
			if (h > 23) h = 0;
			s_wtHour = (uint8_t)h;
		}
		else
		{
			int m = (int)s_wtMin + delta;
			if (m < 0) m = 59;
			if (m > 59) m = 0;
			s_wtMin = (uint8_t)m;
		}
		EncoderResetState();
		return PLANT_EDITOR_ACTIVE;
	}

	if (buttonPressed)
	{
		if (s_wtState == WT_NAV)
		{
			if (s_wtOption == 1)
			{
				// In исключает Now: пока так.
				s_wtNowPending = false;
				wt_init_time_from_work_or_rtc();
				s_wtState = WT_EDIT_HOUR;
			}
			else
			{
				/* Now: фиксируем намерение немедленного полива.
				 * Насос не запускаем во время редактирования — только при Save. */
				s_wtNowPending = true;
				s_wtState = WT_IDLE;
			}
		}
		else if (s_wtState == WT_EDIT_HOUR)
		{
			s_wtState = WT_EDIT_MIN;
		}
		else
		{
			/* WT_EDIT_MIN: подтвердить время In (Т0 только в рабочей копии) */
			wt_confirm_time();
		}
		EncoderResetState();
		return PLANT_EDITOR_ACTIVE;
	}

	return PLANT_EDITOR_ACTIVE;
}

static char lastName[PLANT_NAME_MAX_LEN + 1] = {0};
static uint8_t lastCharIdx = 255; // Invalid index to force initial draw

static void PlantEditor_DrawName(void)
{
    // Redraw only if name changed or cursor position changed
    if (strcmp(lastName, workPlant.name) != 0 || lastCharIdx != nameCharIdx)
    {
        I2C_LCD_Clear(I2C_LCD_1);
        I2C_LCD_SetCursor(I2C_LCD_1, 0, 0);
        I2C_LCD_WriteString(I2C_LCD_1, "Enter plant name:");

        I2C_LCD_SetCursor(I2C_LCD_1, 0, 1);
        I2C_LCD_WriteString(I2C_LCD_1, workPlant.name);

        // Pad with underscores for remaining positions (16-колоночная строка LCD)
        for (int i = strlen(workPlant.name); i < PLANT_NAME_MAX_LEN; i++)
        {
            I2C_LCD_WriteChar(I2C_LCD_1, '_');
        }

        strcpy(lastName, workPlant.name);
        lastCharIdx = nameCharIdx;
    }

    // Set cursor to current character position (всегда 0..NAME_LAST_EDIT_IDX)
    I2C_LCD_SetCursor(I2C_LCD_1, nameCharIdx, 1);
}

static void PlantEditor_EditChar(int delta)
{
    char *name = workPlant.name;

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
}

/* ---------- Public API ---------- */

void PlantEditor_Enter(Plant_t *plant, bool isNew)
{
    // Защита от нулевого указателя: Draw/EditChar разыменовывают editPlant
    if (!plant)
        return;

    editPlant = plant;
    isNewPlant = isNew;
    /* Рабочая копия — независимая копия исходного состояния. */
    memcpy(&workPlant, plant, sizeof(workPlant));
    memcpy(&origPlant, &workPlant, sizeof(origPlant));
    active = true;
    state = EDIT_STATE_NAVIGATE;
    visibleIdx = 0;
    inValueEdit = false;
    nameCharIdx = 0;
    s_wtOption = 0;
    s_wtState = WT_IDLE;
    s_wtInSet = false;
    /* Now живёт только внутри одной сессии редактора: новый вход не
     * наследует отложенное намерение предыдущей сессии. */
    s_wtNowPending = false;
    wt_init_time_from_work_or_rtc();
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
    return memcmp(&workPlant, &origPlant, sizeof(workPlant)) != 0;
}

void PlantEditor_ClearDirty(void)
{
    memcpy(&origPlant, &workPlant, sizeof(origPlant));
}

bool PlantEditor_HasPendingAction(void)
{
    return s_wtNowPending;
}

const char *PlantEditor_GetLabel(void)
{
    if (!editPlant)
        return "";

    int arrIdx = getVisibleIndex(&workPlant, (int)visibleIdx);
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

    int arrIdx = getVisibleIndex(&workPlant, (int)visibleIdx);
    if (arrIdx < 0)
        return "--";

    const PlantMenuItem *item = &plantMenu[arrIdx];
    void *ptr = (uint8_t*)&workPlant + item->offset;

    switch (item->type)
    {
    case TYPE_BOOL:
    {
        if (item->id == PLANT_SETTINGS_WATERING_MODE)
            return Plant_GetWateringMode(&workPlant) == WATERING_MODE_TIMER ? "Timer" : "Moisture";
        PlantFlags_t flag = (PlantFlags_t)item->offset;
        return PlantGetFlag(&workPlant, flag) ? "ON" : "OFF";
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
        return workPlant.name[0] != '\0' ? workPlant.name : "--";
    }
    case TYPE_WATERING:
        return wt_get_value();
    default:
        return "--";
    }
}

bool PlantEditor_IsValueEditing(void)
{
	return inValueEdit;
}

int8_t PlantEditor_WateringTimeSegment(void)
{
	if (s_wtState == WT_EDIT_HOUR)
		return 0;
	if (s_wtState == WT_EDIT_MIN)
		return 1;
	return -1;
}

/* ---------- Единое сохранение и применение ---------- */

/* Применить рабочую копию к исходному экземпляру, записать в PlantStore,
 * применить конфигурацию к работающей системе и выполнить отложенные
 * физические действия (пуск насоса при Now). Возвращает true при успехе. */
bool PlantEditor_Commit(void)
{
	if (editPlant == 0)
		return false;

	int idx = plant_index_of(editPlant);
	if (idx < 0)
		return false;

	uint32_t t0 = 0;

	/* Если пользователь выбрал Now — точка отсчёта T0 по актуальному RTC.
	 * RTC недействителен — прерываем Commit с ошибкой, не сбрасывая намерение
	 * Now (повтор Save возможен после появления валидного времени). */
	if (s_wtNowPending)
	{
		if (!DS1302_IsTimeValid())
			return false;

		DateTime_t now;
		DS1302_GetTime(&now);
		t0 = Watering_ComputeEpochToday(now.hour, now.min);
		workPlant.wateringStartTime = t0;
		workPlant.wateringTimerInitialized = 1;
	}

	/* Итоговая конфигурация сформирована в workPlant отдельно от исходного объекта.
	 * Сохраняем исходный образ Store, чтобы при отказе Flash восстановить его. */
	Plant_t original = *editPlant;

	/* Пишем итоговую конфигурацию во Flash через экземпляр Store. */
	memcpy(editPlant, &workPlant, sizeof(workPlant));
	if (!PlantStore_SavePlant((uint8_t)idx))
	{
		/* Отказ записи: восстановить исходный объект PlantStore.
		 * Рабочая копия, отложенные действия, dirty и редактор не сбрасываются —
		 * Save можно повторить. */
		memcpy(editPlant, &original, sizeof(original));
		return false;
	}

	/* Применить конфигурацию к работающей системе (расписание / насос). */
	if (Plant_GetWateringMode(&workPlant) == WATERING_MODE_TIMER
	    && workPlant.wateringTimerInitialized)
	{
		if (t0 != 0)
		{
			/* Now: запустить насос немедленно и пересчитать расписание от T0. */
			Watering_StartNowAt((uint8_t)idx, t0);
		}
		else
		{
			/* Сохранённое расписание: пересчитать границу, без пуска насоса. */
			Watering_StartAt((uint8_t)idx, workPlant.wateringStartTime);
		}
	}

	/* Сохранение и применение отложенного действия завершены — только теперь
	 * снимаем флаг. При любом отказе выше намерение Now сохраняется. */
	s_wtNowPending = false;

	/* Снимок исходного состояния обновляется: изменения закоммичены. */
	memcpy(&origPlant, &workPlant, sizeof(origPlant));

	/* После успешного коммита запись больше не считается "новой" —
	 * повторный Discard не должен удалять её из Store. */
	isNewPlant = false;

	return true;
}

void PlantEditor_Discard(void)
{
	/* Сбросить отложенные действия текущей сессии (Now, подтверждённый In). */
	s_wtNowPending = false;
	s_wtInSet = false;
	s_wtState = WT_IDLE;

	/* Растение, только что добавленное в Store при создании, удаляется из Store.
	 * Существующая запись при Discard не трогается. Индексы остальных записей
	 * сдвигаются стандартным PlantStore_Delete — без нарушения других записей. */
	if (isNewPlant && editPlant != 0)
	{
		int idx = plant_index_of(editPlant);
		if (idx >= 0)
			PlantStore_Delete((uint8_t)idx);
	}

	/* Закрыть редактор, не сохраняя рабочую копию в PlantStore. */
	active = false;
	editPlant = 0;
	isNewPlant = false;
	EncoderResetState();
}

PlantEditorResult PlantEditor_Handle(int delta, uint8_t buttonPressed, uint8_t longPressed)
{
    if (!active || editPlant == 0)
        return PLANT_EDITOR_DONE;

    /* --- Name editing sub-mode --- */
    if (state == EDIT_STATE_EDIT_NAME)
    {
        char *name = workPlant.name;

        if (longPressed)
        {
            state = EDIT_STATE_NAVIGATE;
            active = false;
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
    int arrIdx = getVisibleIndex(&workPlant, (int)visibleIdx);
    const PlantMenuItem *item = &plantMenu[arrIdx];

    /* Watering? обрабатывает свой ввод (включая долгое нажатие) самостоятельно. */
    if (item->type == TYPE_WATERING)
        return wt_handle(delta, buttonPressed, longPressed);

    if (longPressed)
    {
        if (inValueEdit)
        {
            inValueEdit = false;
            EncoderResetState();
            return PLANT_EDITOR_ACTIVE;
        }

        active = false;
        EncoderResetState();
        return PLANT_EDITOR_DONE;
    }

    if (delta != 0)
    {
        if (inValueEdit)
        {
            changeValue(item, &workPlant, delta);
        }
        else
        {
            int visCount = getVisibleCount(&workPlant);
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
            return PLANT_EDITOR_ACTIVE;
        }

        switch(item->type)
        {
        case TYPE_BOOL:
            changeValue(item, &workPlant, 1);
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
