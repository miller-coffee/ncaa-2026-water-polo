// Build helper for 24 kHz Kokoro v1.0. Run from Intermediate/Voices.
#include <windows.h>
#include "onnxruntime_c_api.h"
#include <fstream>
#include <iostream>
#include <vector>
#include <string>
#include <chrono>
#include <filesystem>

int main(int argc,char** argv){
    HMODULE lib=LoadLibraryExW(L"onnxruntime.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!lib)return 1;
    auto get=reinterpret_cast<const OrtApiBase*(ORT_API_CALL*)()>(GetProcAddress(lib,"OrtGetApiBase"));
    if(!get)return 2;
    const OrtApi* ort=get()->GetApi(ORT_API_VERSION);
    if(!ort)return 3;
    auto check=[&](OrtStatus* s){if(s){std::cerr<<ort->GetErrorMessage(s)<<std::endl;exit(4);}};
    OrtEnv* env=nullptr;
    check(ort->CreateEnv(ORT_LOGGING_LEVEL_ERROR,"voice",&env));
    OrtSessionOptions* opts=nullptr;check(ort->CreateSessionOptions(&opts));
    check(ort->SetIntraOpNumThreads(opts,argc>2?atoi(argv[2]):4));
    check(ort->SetSessionGraphOptimizationLevel(opts,ORT_ENABLE_ALL));
    OrtSession* session=nullptr;
    check(ort->CreateSession(env,L"kokoro-v1.0.onnx",opts,&session));
    OrtMemoryInfo* info=nullptr;check(ort->CreateCpuMemoryInfo(OrtArenaAllocator,OrtMemTypeDefault,&info));
    std::ifstream input(argc>1?argv[1]:"lines.txt");
    int count=0;std::string key;int n;float speed;
    auto start=std::chrono::steady_clock::now();
    while(input>>key>>speed>>n){
        if(n<3 || n>512)return 6;
        std::vector<int64_t> ids(n);
        for(auto& i:ids)input>>i;
        float style[256];
        for(auto& f:style)input>>f;
        if(!input)return 7;
        std::string path="cache/"+key+".f32";
        if(std::filesystem::exists(path))continue;
        OrtValue* in[3]={};OrtValue* output=nullptr;
        int64_t lens[]={1,n},voiceSize[]={1,256},one[]={1};
        check(ort->CreateTensorWithDataAsOrtValue(info,ids.data(),n*8,lens,2,ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64,in));
        check(ort->CreateTensorWithDataAsOrtValue(info,style,sizeof(style),voiceSize,2,ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,in+1));
        check(ort->CreateTensorWithDataAsOrtValue(info,&speed,sizeof(speed),one,1,ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,in+2));
        const char* names[]={"input_ids","style","speed"},*out[]={"waveform"};
        check(ort->Run(session,nullptr,names,in,3,out,1,&output));
        OrtTensorTypeAndShapeInfo* dims=nullptr;size_t length=0;
        check(ort->GetTensorTypeAndShape(output,&dims));
        check(ort->GetTensorShapeElementCount(dims,&length));
        void* raw=nullptr;
        check(ort->GetTensorMutableData(output,&raw));
        std::ofstream file(path,std::ios::binary);file.write((char*)raw,length*4);file.close();if(!file)return 8;
        for(auto v:in)ort->ReleaseValue(v);
        ort->ReleaseValue(output);ort->ReleaseTensorTypeAndShapeInfo(dims);
        if(++count<=4 || count%40==0)std::cout<<count<<" "<<key<<" "<<length/24000.<<"s in "<<std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()<<std::endl;
    }
    ort->ReleaseMemoryInfo(info);ort->ReleaseSession(session);ort->ReleaseSessionOptions(opts);ort->ReleaseEnv(env);
    std::cout<<"Rendered "<<count<<std::endl;
}
