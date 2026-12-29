#ifndef CAM_DIAG_INJECT_H
#define CAM_DIAG_INJECT_H

#ifdef __cplusplus
extern "C" {
#endif

#ifdef SUPPORT_DIAG_INJECT
int cam_diag_inject_start(void);

void cam_diag_inject_stop(void);
#endif

#ifdef __cplusplus
}
#endif

#endif 