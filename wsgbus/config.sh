export OPENSSL_DIR="/Users/efurture/wsgdeps/openssl"
export BOOST_DIR="/Users/efurture/wsgdeps/boost"

OS="$(uname -s)"
if [ $OS = "Darwin" ];then
    echo "当前系统是 macOS"
    export CFLAGS="${CFLAGS} -O3  -I${OPENSSL_DIR}/include"
    export CXXFLAGS="${CXXFLAGS} -O3 -I${OPENSSL_DIR}/include"
    ##export LDFLAGS="${LDFLAGS} -L${OPENSSL_DIR}/lib/ -l:${OPENSSL_DIR}/lib/libcrypto.a -l:${OPENSSL_DIR}/lib/libssl.a"
elif [ $OS =  "Linux" ];then
    echo "当前系统是 Linux 84"
    export CFLAGS="${CFLAGS} -O3 -I${OPENSSL_DIR}/include -fPIC"
    export CXXFLAGS="${CXXFLAGS} -O3 -I${OPENSSL_DIR}/include -fPIC"
    ##export LDFLAGS="${LDFLAGS} -L${OPENSSL_DIR}/lib64/ -l:${OPENSSL_DIR}/lib/libcrypto.a -l:${OPENSSL_DIR}/lib/libssl.a "
else
    echo "不支持系统: $OS"
fi
