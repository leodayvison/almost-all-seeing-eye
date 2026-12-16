#ifndef OTA_CAM_H
#define OTA_CAM_H

extern volatile bool ota_in_progress;

void initOtaServer(void);
void handleOtaClient(void);

#endif
