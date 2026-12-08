#include<iostream>
#include<chrono>
#include<thread>

using namespace std;
using namespace std::chrono;
typedef unsigned long long ull;



//NOTE:
//if we create multiple threads there is no guarantee which will execute first 



void fun(int x){
    while(x --> 0){
        cout<<x<<" \n";
    }
}

class Base{
    public:
    void operator()(int x){
        while(x --> 0){
            cout<<x<<" ";
        }
        cout<<endl;
    }
};

void solve(){
    auto starttime  = high_resolution_clock::now();

    //1 function pointer
    std::thread t1(fun,10);
    t1.join();

    //2 lambda function
    auto func =[](int x){
        while(x --> 0){
            cout<<x<<" \n";
        }
    };
    std::thread t2(func,12);
    t2.join();

    //3 functor (function object)
    std:: thread t3(Base(),13);
    t3.join();

    //4 Non static member function
    class Base1{
        public:
        void run(int x){
            while(x-- >0){
                cout<<x<<" ";
            }
            cout<<endl;
        }
    };
    Base1 b;
    std::thread t4(&Base1::run,&b,12);//syntax needs to be followed 
    t4.join();



    //5 static member function
    class Base2{
        public:
        static void run(int x){
            while(x-- >0){
                cout<<x<<" ";
            }
            cout<<endl;
        }
    };

    std::thread t5(&Base2::run,12);//syntax needs to be followed 
    t5.join();


    auto endtime    = high_resolution_clock::now();
    auto duration   = duration_cast<microseconds> (endtime - starttime);
    cout<<"duration: "<<duration.count() <<endl;

}



int main(){
    solve();
    return 0;
}