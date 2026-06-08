/**
  ******************************************************************************
  * @file    app_observer_stm32f429_disco.h
  * @brief   Project adapter that keeps Observer integration out of main.c.
  ******************************************************************************
  */

#ifndef APP_OBSERVER_STM32F429_DISCO_H
#define APP_OBSERVER_STM32F429_DISCO_H

#ifdef __cplusplus
extern "C" {
#endif

void AppObserver_Init(void);
void AppObserver_LvTaskHandler(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_OBSERVER_STM32F429_DISCO_H */
