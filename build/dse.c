int test1() {
    int a;
    int b;

    a = 10;   // DEAD 
    a = 20;   // DEAD   
    a = 30;   

    b = 5;    // DEAD 
    b = 99;   

    return a + b;
}

int test2(int x) {
    int a = x + 1;   
    int result = a * 2;

    a = 999;   // DEAD 
    return result;
}

int test3() {
    int a;

    a = 1;         // DEAD
    a = 2;         
    int tmp = a;   
    a = 3;         //DEAD
    a = 4;        

    return tmp + a;
}