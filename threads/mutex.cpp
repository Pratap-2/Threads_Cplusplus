#include<iostream>
#include<thread>
#include<mutex>

using namespace std;

int amount =0;

mutex m;


void add(){//problem of race condition
    ++amount;
}


void add_with_mutex(){
    m.lock();
    ++amount;
    m.unlock();
}

int main(){
    std::thread t1(add_with_mutex);
    std::thread t2(add_with_mutex);

    cout<<t1.get_id()<<endl;
    cout<<t2.get_id()<<endl;


    t1.join();
    t2.join();

    // for(int i=0;i<=100;i++)
    // {//only one thread is created again and again here checked via their ids
    //     std::thread t(add);
    //     cout<<t.get_id()<<endl;
    //     t.join();
    // }

    cout<<amount<<endl;
}