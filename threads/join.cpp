#include<iostream>
#include<thread>
#include<chrono>

using namespace std;

// join ka code

void run(int x){
    while(x --> 0){
        cout<<"Hi Prady"<<endl;
    }
    std::this_thread::sleep_for(chrono::seconds(5));
}

//NOTES:

//JOIN NOTES
//1. once a thread is strted we wait for this thread to finish by calling join() function on thread object 
//2. Double join will result into the program termination 
//3. if needed we should check thread is joinable before joining. (using joinable() function)


int main(){
    std::thread t1(run,10);
    cout<<"main() before"<<endl;

    t1.join();

    if(t1.joinable()) //#used because many times in production environment we write many joins but all the thread joins is not possible hnece we follow this design
        t1.join();

    cout<<"main() after"<<endl;

}

