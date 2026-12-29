#ifndef GDC_UTILS_UTILS_H
#define GDC_UTILS_UTILS_H

#include <fstream>
#include <iostream>
#include <cstring>
#include <unistd.h>
#include <stdint.h>

//#include "vio/hb_vio_interface.h"

// filename: file to read
// buff: content of file, memory is allocated by the func, and has to release by user.
uint64_t read_file(const char * filename, char **buff);

bool is_yuv_or_nv12(const std::string& filename);

int read_yuv420_file(const char *filename, char *addr0, char *addr1, uint32_t y_size);
int read_jpg_file_as_nv12(const char *filename, char *addr0, char *addr1);
int read_img_as_nv12(const std::string& filename, hb_vio_buffer_t * vio_buf, int32_t width, int32_t height);

int dump_to_nv12(const char *filename, char *srcBuf, char *srcBuf1, unsigned int size, unsigned int size1);
int dump_to_nv12_y(const char *filename, char *srcBuf, unsigned int size);
int dump_nv12_to_png(const char filename[], char *srcBuf, char *srcBuf1, int height, int width);
int dump_nv12_to_png(const char filename[], char *srcBuf, char *srcBuf1, int height, int width, int step);
int dump_img_to_file(const std::string &file_name, hb_vio_buffer_t * vio_buf);
int gdc_cfg_bin_gen(const char *layout_file, void **cfg_buf, uint64_t *config_size);
int parse_yuv_from_buffer(const void* buffer, int width, int height, char *addr0, char *addr1);
int fill_buffer_with_yuv(void* buffer, int width, int height, const char *addr0, const char *addr1);

#endif