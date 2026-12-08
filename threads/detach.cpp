#include<iostream>
#include<thread>
#include<chrono>
using namespace std;



//NOTES
//DETACH NOTES

//1.This is used to detach newly create thread from the parent thread 
//2.always check before detaching the thread that it is joinable else 
//we may end up double detaching and double detaching will result into program termination
//3. if we have detached thread and main function is returning then the detached thread execution is suspended 




void run(int x){
    while(x --> 0){
        cout<<x<< "-> APS" <<endl;
    }
    std::this_thread::sleep_for(chrono::seconds(5));
}

int main(){
    std::thread t1(run,10);
    cout<<"main before()"<<endl;


    t1.detach(); // detach from the main thread
    std::this_thread::sleep_for(chrono::seconds(5));
    cout<<"main after()"<<endl; // essentially two threads are working simultaneously
    // also the execution of the order of threads cant be predicted before hand and there are 2 threads as of now
}