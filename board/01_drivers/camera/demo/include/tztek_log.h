/***************************************************************************
* COPYRIGHT NOTICE
* Copyright 2019 Horizon Robotics, Inc.
* All rights reserved.
***************************************************************************/
#ifndef J5_VIN_UTILS_HB_UTILS_H_
#define J5_VIN_UTILS_HB_UTILS_H_
#include <stdio.h>
#include <time.h>
#include <sys/time.h>
#include <stdarg.h>
#define RET_ERR 1
#define RET_OK 0

typedef enum vin_log_level {
	VIN_NONE = 0,
	VIN_ERR,
	VIN_WARN,
	VIN_INFO,
	VIN_DEBUG,
	MAX_VIN_LOG_LEVEL
} vin_log_level_e;

#define ANSI_COLOR_RESET   "\x1b[0m"

#define tztek_err(fmt, ...)	 do{ \
    struct timeval tv_cam; \
    struct tm* ptm; \
    char time_string[40]; \
    long milliseconds; \
    gettimeofday(&tv_cam, NULL); \
    ptm = localtime(&tv_cam.tv_sec); \
    strftime(time_string, sizeof(time_string), "%Y-%m-%d %H:%M:%S", ptm); \
    milliseconds = tv_cam.tv_usec / 1000; \
	printf("\033[1m\033[31m[%s.%03ld] %s(%u) %s[ERR] " fmt ANSI_COLOR_RESET "\n", \
           time_string, milliseconds, __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__); \
    fflush(stdout); \
}while (0)

#define tztek_warn(fmt, ...)	 do{ \
    struct timeval tv_cam; \
    struct tm* ptm; \
    char time_string[40]; \
    long milliseconds; \
    gettimeofday(&tv_cam, NULL); \
    ptm = localtime(&tv_cam.tv_sec); \
    strftime(time_string, sizeof(time_string), "%Y-%m-%d %H:%M:%S", ptm); \
    milliseconds = tv_cam.tv_usec / 1000; \
	printf("\033[1m\033[33m[%s.%03ld] %s(%u) %s[WARN] " fmt ANSI_COLOR_RESET "\n", \
           time_string, milliseconds, __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__); \
    fflush(stdout); \
}while (0)

#define tztek_dbg(fmt, ...)	 do{ \
    struct timeval tv_cam; \
    struct tm* ptm; \
    char time_string[40]; \
    long milliseconds; \
    gettimeofday(&tv_cam, NULL); \
    ptm = localtime(&tv_cam.tv_sec); \
    strftime(time_string, sizeof(time_string), "%Y-%m-%d %H:%M:%S", ptm); \
    milliseconds = tv_cam.tv_usec / 1000; \
	printf("\033[1m\033[36m[%s.%03ld] %s(%u) %s[DEBUG] " fmt ANSI_COLOR_RESET "\n", \
           time_string, milliseconds, __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__); \
    fflush(stdout); \
}while (0)

#define tztek_info(fmt, ...)	 do{ \
    struct timeval tv_cam; \
    struct tm* ptm; \
    char time_string[40]; \
    long milliseconds; \
    gettimeofday(&tv_cam, NULL); \
    ptm = localtime(&tv_cam.tv_sec); \
    strftime(time_string, sizeof(time_string), "%Y-%m-%d %H:%M:%S", ptm); \
    milliseconds = tv_cam.tv_usec / 1000; \
	printf("\033[1m\033[32m[%s.%03ld] %s(%u) %s[INFO] " fmt ANSI_COLOR_RESET "\n", \
           time_string, milliseconds, __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__); \
    fflush(stdout); \
}while (0)

#define tztek_crit(fmt, ...)	 do{ \
    struct timeval tv_cam; \
    struct tm* ptm; \
    char time_string[40]; \
    long milliseconds; \
    gettimeofday(&tv_cam, NULL); \
    ptm = localtime(&tv_cam.tv_sec); \
    strftime(time_string, sizeof(time_string), "%Y-%m-%d %H:%M:%S", ptm); \
    milliseconds = tv_cam.tv_usec / 1000; \
	printf("\033[1m\033[35m[%s.%03ld] %s(%u) %s[CRIT] " fmt ANSI_COLOR_RESET "\n", \
           time_string, milliseconds, __FILE__, __LINE__, __FUNCTION__, ##__VA_ARGS__); \
    fflush(stdout); \
}while (0)

#endif //J5_VIN_UTILS_HB_UTILS_H_