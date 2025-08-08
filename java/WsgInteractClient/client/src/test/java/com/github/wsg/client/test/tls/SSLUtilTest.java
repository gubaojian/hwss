package com.github.wsg.client.test.tls;

import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.inner.util.SSLUtil;

import javax.net.ssl.SSLSocketFactory;
import java.net.URISyntaxException;
import java.util.Arrays;

public class SSLUtilTest {

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        ConnConfig connConfig = new ConnConfig();
        connConfig.setTargetId("122222");
        connConfig.setConnectServerUri("ws://baidu.com:9002/admin?role=admin&adminAppId=081713074824&adminAppSecret=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfw");
        connConfig.setConnectServerIp("127.0.0.1");
        connConfig.setCertFileUrl("/test.pem");


        SSLSocketFactory context =  SSLUtil.createCustomSslSocketFactory(connConfig);


        System.out.println(Arrays.toString(context.getSupportedCipherSuites()));


    }
}
