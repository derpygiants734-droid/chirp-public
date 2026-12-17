#pragma once
#include <array>
#include <algorithm>
#include <cstring>
#include <string>

// Chirp clips contain a 44-byte WAV header and signed 16-bit mono PCM.
inline void scaleSound(std::string &wav,int master,int sender){
 const int gain=std::clamp(master,0,100)*std::clamp(sender,0,100);
 for(size_t i=44;i+1<wav.size();i+=2){
  short sample;
  std::memcpy(&sample,&wav[i],2);
  sample=short(int(sample)*gain/10000);
  std::memcpy(&wav[i],&sample,2);
 }
}
struct Grid {
 int cols,rows,width,height;
 Grid(int size,bool list){
  cols=list?1:std::array<int,3>{5,3,3}[size];
  height=list?std::array<int,3>{60,72,90}[size]:std::array<int,3>{90,120,180}[size];
  rows=360/height;
  width=786/cols;
 }
 int count()const{return rows*cols;}
 int index(int x,int y)const{
  x-=273;y-=165;
  if(x<0||y<0||x>=cols*width||y>=rows*height||x%width>=width-12||y%height>=height-12)return -1;
  return y/height*cols+x/width;
 }
};

#include <filesystem>
#include <fstream>
#include <cstdint>
// Use the WAV byte rate and data chunk, including files with extra RIFF chunks.
inline int clipSeconds(const std::filesystem::path &path){
 std::ifstream f(path,std::ios::binary);
 char head[12];
 if(!f.read(head,12)||std::memcmp(head,"RIFF",4)||std::memcmp(head+8,"WAVE",4))return -1;
 uint32_t rate=0,length=0;
 char tag[4];
 while(f.read(tag,4)&&f.read(reinterpret_cast<char*>(&length),4)){
  if(length>64000000)return -1;
  if(!std::memcmp(tag,"fmt ",4)&&length>=16){
   f.seekg(8,std::ios::cur);f.read(reinterpret_cast<char*>(&rate),4);length-=12;
  }else if(!std::memcmp(tag,"data",4)&&rate){
   return int((uint64_t(length)*2+rate)/(2ULL*rate));
  }
  f.seekg(length+(length&1),std::ios::cur);
 }
 return -1;
}
