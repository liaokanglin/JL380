#ifndef DelayEstimateVL_H
#define DelayEstimateVL_H
#define DelayEstimate_InvalidDelay -10000

enum MAXLENGTH_Set {
    DERM8192,
    DERM4096,
    DERM2048,
    DERM1024,
};

#ifdef __cplusplus
extern "C"
{
#endif
int DelayEstimateVL_GetMiniFrameSize(enum MAXLENGTH_Set LenMode);
int DelayEstimateVL_QueryBufSize(int is_wideband, enum MAXLENGTH_Set LenMode);
int DelayEstimateVL_QueryTempBufSize(enum MAXLENGTH_Set LenMode);
void DelayEstimateVL_Init(void *DlyEstRunBuffer, int is_wideband, float EngThr, int ValidThr, enum MAXLENGTH_Set LenMode);
int DelayEstimateVL_Process(void *DlyEstRunBuffer, void *DelayEstimatetempBuffer, short *far, short *near, int npoint);
void DelayEstimateVL_Config(void *DlyEstRunBuffer, int ConfigType, int *ConfigData);
#ifdef __cplusplus
}
#endif
#endif/*DelayEstimateVL_H*/
