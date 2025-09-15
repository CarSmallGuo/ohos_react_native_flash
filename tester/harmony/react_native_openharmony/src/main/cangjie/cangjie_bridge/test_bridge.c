//
// Created on 2025/9/15.
//
// Node APIs are not fully supported. To solve the compilation error of the interface cannot be found,
// please include "napi/native_api.h".

//
// Created on 2025/9/12.
//
// Node APIs are not fully supported. To solve the compilation error of the interface cannot be found,
// please include "napi/native_api.h".

#ifdef __cplusplus
extern "C" {
#endif
    typedef void (*cjlog)(const char *);

    static cjlog LogInstance;

    void set_callback_of_cjlog(cjlog instance) {
        LogInstance = instance;
    }

    extern void test_hiLogOfCJ(const char* data){
        LogInstance(data);
    }
#ifdef __cplusplus
}
#endif


