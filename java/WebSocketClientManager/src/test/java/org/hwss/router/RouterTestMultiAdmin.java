package org.hwss.router;

import com.alibaba.fastjson2.JSON;
import org.apache.commons.lang3.RandomStringUtils;
import org.hwss.admin.manager.MessageListener;
import org.hwss.admin.manager.ProtocolKeys;
import org.hwss.admin.manager.ServerWsManager;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;

import java.net.URI;
import java.net.URISyntaxException;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

public class RouterTestMultiAdmin {

    static  boolean showLog = false;
    static volatile long clientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    static Map<String,Object> connectInfo = new HashMap<>();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        URI serverUri = new URI("ws://127.0.0.1:9002/wsg?role=server&serverAppId=081713074824&serverAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfw");
        ServerWsManager serverWsManager = new ServerWsManager(serverUri);
        serverWsManager.setMessageListener(new MessageListener() {
            @Override
            public void onTextMessage(String message, Map<String, Object> source) {

            }

            @Override
            public void onBinaryMessage(byte[] message, Map<String, Object> source) {

            }
        });
        serverWsManager.connect();
        ServerWsManager serverWsManager2 = new ServerWsManager(serverUri);
        serverWsManager2.connect();
        URI clientUri = new URI("ws://127.0.0.1:9001/wsg?role=client&appId=434608808308&appToken=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El");
        WebSocketClient client = new WebSocketClient(clientUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String message) {
                if (message.startsWith("{") || message.endsWith("}")) {
                    connectInfo = JSON.parseObject(message);
                }
                if (message.startsWith("#start_")) {
                    clientHandlerMessageStart = System.currentTimeMillis();
                }
                if (clientReceiveMessageCount.get() % 10000 == 0) {
                    System.out.println("client receive messageCount  " + clientReceiveMessageCount
                            + " " + (System.currentTimeMillis() - clientHandlerMessageStart));
                }
                clientReceiveMessageCount.incrementAndGet();
                if (message.startsWith("#end_")) {
                    System.out.println("client receive message end " +
                            (System.currentTimeMillis() - clientHandlerMessageStart)
                            + " receive message " + clientReceiveMessageCount.get()
                    );
                }
            }

            @Override
            public void onClose(int i, String s, boolean b) {

            }

            @Override
            public void onError(Exception e) {

            }
        };
        client.connectBlocking();
        client.send("connInfo");
        Thread.sleep(3000);
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);
        String hwssId = (String) connectInfo.get(ProtocolKeys.HWSSID);
        String connId = (String) connectInfo.get(ProtocolKeys.CONNID);
        System.out.println("hwssId " + hwssId + " connId " + connId);
        serverWsManager.sendTextMessage(hwssId, connId, "#start_");
        for(int i=0; i < 10000*200; i++) {
            serverWsManager.sendTextMessage(hwssId, connId, message);
            serverWsManager2.sendTextMessage(hwssId, connId, message);
        }
        serverWsManager.sendTextMessage(hwssId, connId, "#end_");
        System.out.println("server send message end " + (System.currentTimeMillis() - start));
    }
}
