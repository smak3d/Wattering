/*
 * encoder.h — тестовая заглушка для изолированной сборки plant_editor.c.
 * plant_editor.c использует только EncoderResetState(); остальные функции
 * энкодера этому модулю не нужны.
 */
#ifndef TEST_ENCODER_H_
#define TEST_ENCODER_H_

#include <stdint.h>

void EncoderResetState(void);

#endif /* TEST_ENCODER_H_ */
