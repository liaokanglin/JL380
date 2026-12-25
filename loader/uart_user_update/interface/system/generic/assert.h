#ifndef  __ASSERT_H__
#define  __ASSERT_H__

#include "typedef.h"
#include "printf.h"

extern const u32 config_asser;
extern void chip_reset();


//release 会被优化掉，不生成任何代码
#define assert_d(a,...)   \
        do { \
            if(config_asser && libs_debug){\
                if(!(a)){ \
					printf("cpu %d file:%s, line:%d",current_cpu_id(), __FILE__, __LINE__); \
					printf("ASSERT-FAILD: "#a" "__VA_ARGS__); \
                    {\
                        while(1);\
                    }\
                } \
            } \
        }while(0);



#define ASSERT(a,...)   \
		do { \
			if(config_asser){\
				if(!(a)){ \
					printf("cpu %d file:%s, line:%d",current_cpu_id(), __FILE__, __LINE__); \
					printf("ASSERT-FAILD: "#a" "__VA_ARGS__); \
                    cpu_assert(__FILE__, __LINE__, a ? true : false, #a); \
				} \
			}else {\
				if(!(a)){ \
                    cpu_assert(NULL, __LINE__, a ? true : false, #a); \
				}\
			}\
		}while(0);

#define ASSERT_RESET(a) \
		do { \
			if(config_asser){\
				if(!(a)){ \
					printf("cpu %d file:%s, line:%d",current_cpu_id(), __FILE__, __LINE__); \
					printf("ASSERT-FAILD: "#a" "__VA_ARGS__); \
                    cpu_assert(__FILE__, __LINE__, a ? true : false, #a); \
				} \
			}else {\
				if(!(a)){ \
                    cpu_assert(NULL, __LINE__, a ? true : false, #a); \
}\
}\
} while (0);

#define cpu_assert(...) 	chip_reset()
#define cpu_reset chip_reset

#endif  /*ASSERT_H*/
