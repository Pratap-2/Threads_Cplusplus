#include<iostream>
#include<thread>
#include<chrono>

using namespace std;
using namespace std::chrono;
typedef unsigned long long ull;




ull oddsum = 0 , evesum = 0;


void findeven(ull st,ull ed){
    for(ull i =st;i<=ed;i++){
        if((i%2==0)){
            evesum += i;
        }
    }
}


void findodd(ull st,ull ed){
    for(ull i=st;i<=ed;i++){
        if(i&1){
            oddsum += i;
        }
    }
}


int main(){
    ull st =0 , end = 1900000000;
    auto starttime  = high_resolution_clock::now();

    std::thread t1(findeven,st,end);
    std::thread t2(findodd,st,end);
    t1.join();
    t2.join();

    auto endtime    = high_resolution_clock::now();
    auto duration   = duration_cast<microseconds> (endtime - starttime);
    cout<<"Oddsum: "<<oddsum<<endl;
    cout<<"Evesum: "<<evesum<<endl;


    cout<<"duration: "<<duration.count() <<endl;
}
