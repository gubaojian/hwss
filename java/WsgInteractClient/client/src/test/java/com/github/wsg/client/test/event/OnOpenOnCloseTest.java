package com.github.wsg.client.test.event;

import com.github.wsg.client.ConnConfig;
import com.github.wsg.client.OnMessageListener;
import com.github.wsg.client.WsgInteractClient;
import com.github.wsg.client.inner.WebSocketConnClient;
import com.github.wsg.client.test.config.ConnCreator;
import org.java_websocket.client.WebSocketClient;
import org.java_websocket.handshake.ServerHandshake;

import java.net.URISyntaxException;
import java.nio.ByteBuffer;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;

public class OnOpenOnCloseTest {

    public static void main(String[] args) throws URISyntaxException, InterruptedException {
        ConnConfig connConfig = ConnCreator.getAdminWsConnConfig();
        WsgInteractClient wsgInteractClient = new WsgInteractClient();
        wsgInteractClient.addWsgAdmin(connConfig);
        wsgInteractClient.setMessageListener(new OnMessageListener() {
            @Override
            public void onOpen(String connId, Map<String, Object> source) {
                super.onOpen(connId, source);
                System.out.println("client conn open " + connId + " " + source);
            }

            @Override
            public void onClose(String connId, Map<String, Object> source) {
                super.onClose(connId, source);
                System.out.println("client conn close " + connId + " " + source);
            }
        });
        wsgInteractClient.connect();
        Thread.sleep(500);
        System.out.println("admin client has connect");
        List<Thread> threads = new ArrayList<Thread>();
        for(int i=0; i<4; i++) {
            Thread thread = new Thread(new Runnable() {
                @Override
                public void run() {
                    try {
                        openOnClientConnection();
                    } catch (InterruptedException e) {
                        throw new RuntimeException(e);
                    }
                }
            });
            thread.start();
            threads.add(thread);
        }

        for(Thread thread : threads) {
            thread.join();
        }

    }

    private static  void openOnClientConnection() throws InterruptedException {
        WebSocketClient client =  new WebSocketConnClient(ConnCreator.getClientWsConnConfig()) {
            @Override
            public void onOpen(ServerHandshake serverHandshake) {

            }

            @Override
            public void onMessage(String s) {

            }

            @Override
            public void onMessage(ByteBuffer bytes) {
                super.onMessage(bytes);
            }

            @Override
            public void onClose(int i, String s, boolean b) {
                System.out.println("close reason " + s);
            }

            @Override
            public void onError(Exception e) {
                e.printStackTrace();
            }
        };
        client.connectBlocking();
        Thread.sleep(1000);
        client.close(1008, "close by handle after two minutes");
    }
}
