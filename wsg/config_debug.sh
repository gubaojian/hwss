export OPENSSL_DIR="/Users/efurture/cdeps_debug/openssl"

## export OPENSSL_DIR="/Users/efurture/wsgdeps/openssl"

OS="$(uname -s)"
if [ $OS = "Darwin" ];then
    echo "当前系统是 macOS debug 模式"
    export CFLAGS="${CFLAGS} -g -O0 -Wall -Wextra -Iinclude -fPIC -I${OPENSSL_DIR}/include"
    export CXXFLAGS="${CXXFLAGS} -g -O0 -Wall -Wextra -Iinclude -fPIC -I${OPENSSL_DIR}/include"
    ## export LDFLAGS="${LDFLAGS} -L${OPENSSL_DIR}/lib/ -lcrypto -lssl"
elif [ $OS =  "Linux" ];then
    echo "当前系统是 Linux 84 debug 模式"
    export CFLAGS="${CFLAGS} -g -O0 -Wall -Wextra -Iinclude -fPIC -I${OPENSSL_DIR}/include"
    export CXXFLAGS="${CXXFLAGS} -g -O0 -Wall -Wextra -Iinclude -fPIC -I${OPENSSL_DIR}/include"
    ## export LDFLAGS="${LDFLAGS} -L${OPENSSL_DIR}/lib64/ -lcrypto -lssl"
else
    echo "不支持系统: $OS"
fi
