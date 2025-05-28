package org.wsg.bus;

import com.alibaba.fastjson2.JSON;
import org.apache.commons.lang3.RandomStringUtils;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;
import org.wsg.admin.manager.MessageListener;
import org.wsg.admin.manager.ProtocolKeys;
import org.wsg.admin.manager.WsgInteractService;

import java.net.URI;
import java.net.URISyntaxException;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * bus流量暂时不经过wsg绕,这样效率更高效。
 * 直接走wsgbus连接，由总线进行分发，wsg专注一点。这样更网络路由高效。
 * */
public class BusPusherTestMultiClient {

    static  boolean showLog = false;

    static volatile long oneClientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger oneClientReceiveMessageCount = new AtomicInteger();
    static Map<String,Object> oneClientConnectInfo = new HashMap<>();

    static volatile long twoClientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger twoClientReceiveMessageCount = new AtomicInteger();
    static Map<String,Object> twoClientConnectInfo = new HashMap<>();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        String busId = "wsgBusId_685208380980";
        URI busPusherUri = new URI("ws://127.0.0.1:6001/wsgbus?role=pusher&pusherAppId=181713074824&pusherAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfg");
        WsgInteractService wsgInteractService = new WsgInteractService();
        wsgInteractService.addWsgBusPusher(busId, busPusherUri);
        wsgInteractService.setMessageListener(new MessageListener() {
            @Override
            public void onTextMessage(String message, Map<String, Object> source) {

            }

            @Override
            public void onBinaryMessage(byte[] message, Map<String, Object> source) {

            }
        });
        wsgInteractService.connect();
        URI oneClientUri = new URI("ws://127.0.0.1:9001/wsg?role=client&appId=434608808308&appToken=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El");
        WebSocketClient oneClient = new WebSocketClient(oneClientUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String message) {
                if (message.startsWith("{") || message.endsWith("}")) {
                    oneClientConnectInfo = JSON.parseObject(message);
                }
                if (message.startsWith("#start_")) {
                    oneClientHandlerMessageStart = System.currentTimeMillis();
                }
                if (oneClientReceiveMessageCount.get() % 10000 == 0) {
                    System.out.println("one client receive messageCount  " + oneClientReceiveMessageCount
                            + " " + (System.currentTimeMillis() - oneClientHandlerMessageStart));
                }
                oneClientReceiveMessageCount.incrementAndGet();
                if (message.startsWith("#end_")) {
                    System.out.println("one client receive message end " +
                            (System.currentTimeMillis() - oneClientHandlerMessageStart)
                            + " receive message " + oneClientReceiveMessageCount.get()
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
        oneClient.connectBlocking();
        oneClient.send("connInfo");


        URI twoClientUri = new URI("ws://127.0.0.1:9001/wsg?role=client&appId=434608808308&appToken=mtnXNik41BYaUSNgLDxWmxoDCmUyl9El");
        WebSocketClient twoClient = new WebSocketClient(oneClientUri) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String message) {
                if (message.startsWith("{") || message.endsWith("}")) {
                    twoClientConnectInfo = JSON.parseObject(message);
                }
                if (message.startsWith("#start_")) {
                    twoClientHandlerMessageStart = System.currentTimeMillis();
                }
                if (twoClientReceiveMessageCount.get() % 10000 == 0) {
                    System.out.println("two client receive messageCount  " + twoClientReceiveMessageCount
                            + " " + (System.currentTimeMillis() - twoClientHandlerMessageStart));
                }
                twoClientReceiveMessageCount.incrementAndGet();
                if (message.startsWith("#end_")) {
                    System.out.println("two client receive message end " +
                            (System.currentTimeMillis() - twoClientHandlerMessageStart)
                            + " receive message " + twoClientReceiveMessageCount.get()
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
        twoClient.connectBlocking();
        twoClient.send("connInfo");


        Thread.sleep(3000);
        long start = System.currentTimeMillis();
        String message = RandomStringUtils.randomAlphanumeric(1024);
        String client1WsgId = (String) oneClientConnectInfo.get(ProtocolKeys.WSGID);
        String client1ConnId = (String) oneClientConnectInfo.get(ProtocolKeys.CONNID);
        String client2WsgId = (String) twoClientConnectInfo.get(ProtocolKeys.WSGID);
        String client2ConnId = (String) twoClientConnectInfo.get(ProtocolKeys.CONNID);
        System.out.println("wsgId " + client1WsgId+ " connId " + client1ConnId);
        wsgInteractService.sendTextMessage(client1ConnId, client1ConnId , "#start_");
        wsgInteractService.sendTextMessage(client2ConnId, client2ConnId , "#start_");
        for(int i=0; i < 10000*200; i++) {
            wsgInteractService.sendTextMessage(client1WsgId, client1ConnId , message);
            wsgInteractService.sendTextMessage(client2WsgId, client2ConnId , message);
        }
        wsgInteractService.sendTextMessage(client1WsgId, client1ConnId , "#end_");
        wsgInteractService.sendTextMessage(client2WsgId, client2ConnId , "#end_");
        System.out.println("server send message end " + (System.currentTimeMillis() - start));
    }
}
