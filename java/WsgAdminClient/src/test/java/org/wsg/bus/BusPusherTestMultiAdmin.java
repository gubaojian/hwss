package org.wsg.bus;

import com.alibaba.fastjson2.JSON;
import org.apache.commons.lang3.RandomStringUtils;
import org.wsg.admin.manager.MessageListener;
import org.wsg.admin.manager.ProtocolKeys;
import org.wsg.admin.manager.WsgInteractService;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;

import java.net.URI;
import java.net.URISyntaxException;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * router流量暂时不经过wsg绕，集群规模大时无效流量多,这样效率更高效。
 * 直接走router连接，wsg专注一点。这样更网络路由高效。
 * */
public class BusPusherTestMultiAdmin {

    static  boolean showLog = false;
    static volatile long clientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    static Map<String,Object> connectInfo = new HashMap<>();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        URI serverUri = new URI("ws://127.0.0.1:9002/wsg?role=admin&adminAppId=081713074824&adminAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfw");
        String wsgId = "ws_685208380980";
        String busId = "wsgBusId_685208380980";
        URI busPusherUri = new URI("ws://127.0.0.1:6001/wsgbus?role=pusher&pusherAppId=181713074824&pusherAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfg");

        WsgInteractService wsgInteractService = new WsgInteractService();
        //wsgService.addWsgAdmin(wsgId, serverUri);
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
        String wsgId3 = "ws_685208380980";
        WsgInteractService wsgInteractService2 = new WsgInteractService();
        //wsgService2.addWsgAdmin(wsgId3, serverUri);
        wsgInteractService2.addWsgBusPusher(busId, busPusherUri);
        wsgInteractService2.connect();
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
        String wsgId2 = (String) connectInfo.get(ProtocolKeys.WSGID);
        String connId = (String) connectInfo.get(ProtocolKeys.CONNID);
        System.out.println("wsgId " + wsgId2 + " connId " + connId);
        wsgInteractService.sendTextMessage(wsgId2, connId, "#start_");
        for(int i=0; i < 10000*200; i++) {
            wsgInteractService.sendTextMessage(wsgId2, connId, message);
            wsgInteractService2.sendTextMessage(wsgId2, connId, message);
        }
        wsgInteractService.sendTextMessage(wsgId2, connId, "#end_");
        System.out.println("server send message end " + (System.currentTimeMillis() - start));
    }
}
