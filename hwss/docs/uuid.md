## UUID生成方式：
https://github.com/crashoz/uuid_v4 
https://github.com/mariusbancila/stduuid/
https://www.boost.org/doc/libs/1_65_0/libs/uuid/uuid.html
https://sourceforge.net/projects/libuuid/


## 速度最快，兼容性问题可能有问题
https://github.com/crashoz/uuid_v4 

## 速度第二
https://github.com/mariusbancila/stduuid/

## 速度第三：
注意随机数发生器，采用 mt19937
https://www.boost.org/doc/libs/1_65_0/libs/uuid/uuid.html

可以采用copy部分内容的header方式引入。

## 速度第四：

https://sourceforge.net/projects/libuuid/


 uuid_generate_time 速度比较快，
 uuid_generate_random 速度很慢，暂时不用。