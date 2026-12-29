#ifdef SUPPORT_STITCH 
#include <exception>

#include <fstream>
#include <iostream>
#include <cstring>

#include "hb_vpm_data_info.h"
#include "hb_mem_mgr.h"
#include "hb_vpm_data_info.h"
#include "tztek_log.h"

uint64_t read_file(const char *filename, char **buff) {
  uint64_t file_size = 0;
  std::ifstream ifs(filename, std::ios::in);
  if (!ifs.is_open()) {
    std::cout << "open file" << filename << "failed" << std::endl;
    return -1;
  }
  ifs.seekg(0, std::ios::end);
  file_size = ifs.tellg();
  ifs.seekg(0, std::ios::beg);

  *buff = new char[file_size];

  memset(*buff, 0, file_size);
  ifs.read(*buff, file_size);
  ifs.close();
  return file_size;
}

bool is_yuv_or_nv12(const std::string &filename) {
  std::string extension;
  int64_t dotPosition = filename.find_last_of('.');
  if (dotPosition != static_cast<int64_t>(std::string::npos)) {
    extension = filename.substr(dotPosition);
    return extension == ".yuv" || extension == ".YUV" || extension == ".nv12" ||
           extension == ".NV12";
  }
  return false;
}

int read_yuv420_file(const char *filename, char *addr0, char *addr1,
                     uint32_t y_size) {
  if (filename == NULL || addr0 == NULL || y_size == 0) {
    tztek_err("param.==%s ==%p ==%d",  filename, addr0,
             y_size);
    return -1;
  }

  FILE *Fd = NULL;
  Fd = fopen(filename, "r");
  char *buffer = NULL;

  if (Fd == NULL) {
    tztek_err("open(%s) fail",  filename);
    return -1;
  }

  buffer = (char *)malloc(y_size + y_size / 2);

  if (fread(buffer, 1, y_size, Fd) != y_size) {
    tztek_err("read bin(%s) to addr fail", filename);
    return -1;
  }

  if (fread(buffer + y_size, 1, y_size / 2, Fd) != y_size / 2) {
    tztek_err("read bin(%s) to addr fail", filename);
    return -1;
  }

  memcpy(addr0, buffer, y_size);
  memcpy(addr1, buffer + y_size, y_size / 2);

  fflush(Fd);

  if (Fd) fclose(Fd);
  if (buffer) free(buffer);

  tztek_info("file read(%s), size(%d)",  filename,
           (y_size + y_size / 2));
  return 0;
}

int read_img_as_nv12(const std::string &filename, hb_vio_buffer_t *vio_buf,
                     int32_t width, int32_t height) {
  int ret = 0;
  if (is_yuv_or_nv12(filename)) {
    ret = read_yuv420_file(filename.c_str(), vio_buf->img_addr.addr[0],
                           vio_buf->img_addr.addr[1], width * height);
  } else {

  }
  return ret;
}

int dump_to_nv12(const char *filename, char *srcBuf, char *srcBuf1,
                 unsigned int size, unsigned int size1) {
  FILE *yuvFd = NULL;
  char *buffer = NULL;

  yuvFd = fopen(filename, "w+");

  if (yuvFd == NULL) {
    tztek_err("open(%s) fail", filename);
    return -1;
  }

  buffer = (char *)malloc(size + size1);

  if (buffer == NULL) {
    tztek_err("malloc file");
    fclose(yuvFd);
    return -1;
  }

  memcpy(buffer, srcBuf, size);
  memcpy(buffer + size, srcBuf1, size1);

  fflush(stdout);

  fwrite(buffer, 1, size + size1, yuvFd);

  fflush(yuvFd);

  fclose(yuvFd);

  free(buffer);

  tztek_info("filedump(%s, size(%d) is successed\n", filename, (size + size1));

  return 0;
}

int dump_to_nv12_y(const char *filename, char *srcBuf, unsigned int size) {
  FILE *yuvFd = NULL;
  char *buffer = NULL;

  yuvFd = fopen(filename, "w+");

  if (yuvFd == NULL) {
    tztek_err("open(%s) fail", filename);
    return -1;
  }

  buffer = (char *)malloc(size);

  if (buffer == NULL) {
    tztek_err("malloc file");
    fclose(yuvFd);
    return -1;
  }

  memcpy(buffer, srcBuf, size);

  fflush(stdout);

  fwrite(buffer, 1, size, yuvFd);

  fflush(yuvFd);

  fclose(yuvFd);

  free(buffer);

  tztek_info("filedump(%s, size(%d) is successed", filename, size);

  return 0;
}

int dump_img_to_file(const std::string &file_name, hb_vio_buffer_t *vio_buf) {
  std::string yuv_file_name = file_name;
  dump_to_nv12(yuv_file_name.c_str(), vio_buf->img_addr.addr[0],
               vio_buf->img_addr.addr[1],
               vio_buf->img_addr.height * vio_buf->img_addr.width,
               vio_buf->img_addr.height * vio_buf->img_addr.width / 2);
  return 0;
}

// 函数：将YUV数据填充到buffer中
int fill_buffer_with_yuv(void* buffer, int width, int height, const char *addr0, const char *addr1) {
    try {
        int y_size = width * height;
        int uv_size = y_size / 2;

        // 将Y通道的数据复制到buffer中
        memcpy(buffer, addr0, y_size);

        unsigned char* pBuf = static_cast<unsigned char*>(buffer);
        pBuf += y_size; // 移动到UV部分开始的位置
        memcpy(pBuf, addr1, uv_size);
   
    } catch (std::exception &e) {
        tztek_err("fill_buffer_with_yuv failed!");
        return -1;
    }
    return 0;
}

// 函数：解析buffer中的YUV数据到指定地址
int parse_yuv_from_buffer(const void* buffer, int width, int height, char *addr0, char *addr1) {
    try {
        int y_size = width * height;
        int uv_size = y_size / 2;

        // 将Y通道的数据从buffer复制到addr0
        memcpy(addr0, buffer, y_size);

        const unsigned char* pBuf = static_cast<const unsigned char*>(buffer);
        pBuf += y_size; // 移动到UV部分开始的位置
        memcpy(addr1, pBuf, uv_size);
  
    } catch (std::exception &e) {
        tztek_err("parse_yuv_from_buffer failed!");
        return -1;
    }
    return 0;
}
#endif