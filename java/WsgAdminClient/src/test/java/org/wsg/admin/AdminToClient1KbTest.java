package org.wsg.admin;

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
 * server->client
 * packExecutor默认单线程10万。
 * 如果需要提高QPS,增加pack线程池数量，提示序列化性能，
 * 用connId和Executor绑定，保证有序性。进行绑定提升效率到18-20万。
 * */
public class AdminToClient1KbTest {
    static  boolean showLog = false;
    static volatile long clientHandlerMessageStart = System.currentTimeMillis();
    static volatile AtomicInteger clientReceiveMessageCount = new AtomicInteger();

    static Map<String,Object> connectInfo = new HashMap<>();

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        URI serverUri = new URI("ws://127.0.0.1:9001/wsg?role=admin&adminAppId=081713074824&adminAppToken=Y8FG0tbs7pgujQccNcEABIuW1it2Rhfw");
        String wsgId = "ws_685208380980";
        WsgInteractService wsgInteractService = new WsgInteractService();
        wsgInteractService.addWsgAdmin(wsgId, serverUri);
        wsgInteractService.setMessageListener(new MessageListener() {
            @Override
            public void onTextMessage(String message, Map<String, Object> source) {

            }

            @Override
            public void onBinaryMessage(byte[] message, Map<String, Object> source) {

            }
        });
        wsgInteractService.connect();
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
        String connectWsgId = (String) connectInfo.get(ProtocolKeys.WSGID);
        String connectConnId = (String) connectInfo.get(ProtocolKeys.CONNID);
        System.out.println("wsgId " + wsgId + " connId " + connectConnId);
        wsgInteractService.sendTextMessage(connectWsgId, connectConnId, "#start_");
        for(int i=0; i < 10000*200; i++) {
            wsgInteractService.sendTextMessage(connectWsgId, connectConnId, message);
        }
        wsgInteractService.sendTextMessage(connectWsgId, connectConnId, "#end_");
        System.out.println("server send message end " + (System.currentTimeMillis() - start));
    }
}
