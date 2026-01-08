package com.github.wsg.client.test.config;

import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.inner.util.SSLUtil;

public class ConnCreator {
    static{
        SSLUtil.SSL_DEBUG = true;
    }
    public static ConnConfig getAdminWsConnConfig() {
        String wsgId = "ws_685208380980";
        ConnConfig connConfig = new ConnConfig();
        connConfig.setTargetId(wsgId);
        connConfig.setConnectServerUri("ws://baidu.com:9002/admin?role=admin&adminAppId=081713074824&adminAppSecret=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfw");
        connConfig.setConnectServerIp("127.0.0.1");
        return connConfig;
    }

    public static ConnConfig getAdminWssConnConfig() {
        String wsgId = "wss_685208380980";
        ConnConfig connConfig = new ConnConfig();
        connConfig.setTargetId(wsgId);
        connConfig.setConnectServerUri("wss://baidu.com:9102/admin?role=admin&adminAppId=081713074824&adminAppSecret=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfw");
        connConfig.setConnectServerIp("127.0.0.1");
        connConfig.setCertFileUrl("/example.com.pem");
        return connConfig;
    }



    public static ConnConfig getClientWsConnConfig() {
        String wsgId = "ws_685208380980";
        ConnConfig connConfig = new ConnConfig();
        connConfig.setTargetId(wsgId);
        connConfig.setConnectServerUri("ws://127.0.0.1:9001/client?role=client&appId=434608808308&appSecret=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El&jwtToken=eyJhbGciOiJIUzI1NiJ9.eyJjb25uSWQiOiI3ZDIyOTZjZi1hMzFlLTQ5YjctYWQwZi1hOGRhODlhOWI4NjkiLCJpYXQiOjE3NDc4ODEwODl9.bY72ZsXHB4KjnsJTFyyXV0ygZznmAuf4H51MSYGqjZU");
        connConfig.setConnectServerIp("127.0.0.1");
        return connConfig;
    }


    public static ConnConfig getClientWssConnConfig() {
        String wsgId = "wss_685208380980";
        ConnConfig connConfig = new ConnConfig();
        connConfig.setTargetId(wsgId);
        connConfig.setConnectServerUri("wss://example.com:9101/client?role=client&appId=434608808308&appSecret=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El&jwtToken=eyJhbGciOiJIUzI1NiJ9.eyJjb25uSWQiOiI3ZDIyOTZjZi1hMzFlLTQ5YjctYWQwZi1hOGRhODlhOWI4NjkiLCJpYXQiOjE3NDc4ODEwODl9.bY72ZsXHB4KjnsJTFyyXV0ygZznmAuf4H51MSYGqjZU");
        connConfig.setConnectServerIp("127.0.0.1");
        connConfig.setCertFileUrl("/example.com.pem");
        return connConfig;
    }

    public static ConnConfig getPusherWssConnConfig() {
        String wsgId = "wss_685208380981";
        ConnConfig connConfig = new ConnConfig();
        connConfig.setTargetId(wsgId);
        connConfig.setConnectServerUri("wss://example.com:8002/wsg?role=pusher&pusherAppId=181713074824&pusherAppSecret=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfg");
        connConfig.setConnectServerIp("127.0.0.1");
        connConfig.setCertFileUrl("/example.com.pem");
        return connConfig;
    }


    public static ConnConfig getBusPusherWsConnConfig() {
        String busWsgId = "wsgBusId_685208380980";
        ConnConfig connConfig = new ConnConfig();
        connConfig.setTargetId(busWsgId);
        connConfig.setConnectServerUri("ws://127.0.0.1:6001/wsgbus?role=pusher&pusherAppId=181713074824&pusherAppSecret=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfg");
        connConfig.setConnectServerIp("127.0.0.1");
        return connConfig;
    }


    public static String CMD_QUERY_CONNINFO = "cmdQueryConnInfo";

}
