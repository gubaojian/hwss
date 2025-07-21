package com.wsg.admin.manager;
import org.java_websocket.drafts.Draft_6455;
import com.wsg.admin.manager.inner.BusPushInteractClient;
import com.wsg.admin.manager.inner.PushInteractClient;
import com.wsg.admin.manager.inner.AdminInteractClient;

import java.net.URI;
import java.util.*;
import java.util.concurrent.Executor;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/**
 * admin 角色 接收发送消息wsg消息。
 * pusher角色 只发送消息给wsg，不接受wsg消息。
 * bus 角色，连接到路由消息总线, 用来路由消息到各个wsg网关
 * 其它提高： https://github.com/TooTallNate/Java-WebSocket/pull/1473
 *          自定义连接超时逻辑，在消息多压力大时有作用，关闭前检查队列是否有消息，允许一次pong丢失。
 * */
public class WsgInteractClient {
    private MessageListener messageListener;
    private Map<String, URI> adminMap;
    private Map<String, AdminInteractClient> adminClientMap;
    private Map<String, URI> pusherMap;
    private Map<String, PushInteractClient> pusherClientMap;
    private Map<String, URI> busMap;
    private List<BusPushInteractClient> busPusherClients;

    private int bizMessageExecutorNum;
    private List<Executor> bizMessageExecutor;

    public WsgInteractClient() {
        Draft_6455.useFastMask = true;
        this.adminMap = new HashMap<>();
        this.adminClientMap = new HashMap<>();
        this.pusherMap = new HashMap<>();
        this.pusherClientMap = new HashMap<>();
        this.busMap = new HashMap<>();
        this.busPusherClients = new ArrayList<>();
        this.bizMessageExecutorNum = Math.max(Runtime.getRuntime().availableProcessors()*4, 64);
    }

    /**
     * add admin for manager receive message and receive message
     * */
    public void addWsgAdmin(String wsgId, URI adminUri) {
        String query = adminUri.getQuery();
        if (!query.contains("role=admin")) {
            throw new IllegalArgumentException("admin uri must contains role=admin parameter");
        }
        adminMap.put(wsgId, adminUri);
    }

    /**
     *  add push cluster for sending message to others wsg
     * */
    public void addWsgPusher(String wsgId, URI pushUri) {
        if (adminMap.containsKey(wsgId)) {
            //server 已有连接，无需pusher再连接。
            return;
        }
        String query = pushUri.getQuery();
        if (!query.contains("role=pusher")) {
            throw new IllegalArgumentException("push uri must contains role=pusher parameter");
        }
        pusherMap.put(wsgId, pushUri);
    }

    /**
     *  add bus push for sending message to others wsgbus
     * */
    public void addWsgBusPusher(String busId, URI pushUri) {
        String query = pushUri.getQuery();
        if (!query.contains("role=pusher")) {
            throw new IllegalArgumentException("push uri must contains role=pusher parameter");
        }
        busMap.put(busId, pushUri);
    }


    public void connect() {
        if (adminMap.isEmpty()
            && pusherMap.isEmpty()
            && busMap.isEmpty()) {
            throw new IllegalStateException("WsgService please config admin or pusher");
        }

        //connect wsg admin client
        if (!adminMap.isEmpty()) {
            if (bizMessageExecutor != null) {
                throw new IllegalStateException("WsgService has been init");
            }
            bizMessageExecutor = new ArrayList<>();
            for(int i = 0; i< bizMessageExecutorNum; i++) {
                bizMessageExecutor.add(Executors.newSingleThreadExecutor());
            }
            //connect wsg admin client
            Set<Map.Entry<String, URI>> adminEntries =  adminMap.entrySet();
            for(Map.Entry<String, URI> adminEntry : adminEntries) {
                AdminInteractClient adminInteractClient = new AdminInteractClient(adminEntry.getValue());
                adminInteractClient.setMessageListener(messageListener);
                adminInteractClient.setBizMessageExecutor(bizMessageExecutor);
                adminInteractClient.connect();
                adminClientMap.put(adminEntry.getKey(), adminInteractClient);
            }
        }

        //connect wsg push client
        Set<Map.Entry<String, URI>> pushEntries =  pusherMap.entrySet();
        for(Map.Entry<String, URI> pushEntry : pushEntries) {
            if (adminMap.containsKey(pushEntry.getKey())) {
                //admin 已有连接，无需pusher再连接。
                return;
            }
            PushInteractClient pushInteractClient = new PushInteractClient(pushEntry.getValue());
            pushInteractClient.connect();
            pusherClientMap.put(pushEntry.getKey(), pushInteractClient);
        }

        //connect wsgbus push client
        Set<Map.Entry<String, URI>> busEntries =  busMap.entrySet();
        for(Map.Entry<String, URI> busEntry : busEntries) {
            BusPushInteractClient busPushInteractClient = new BusPushInteractClient(busEntry.getValue());
            busPushInteractClient.connect();
            busPusherClients.add(busPushInteractClient);
        }
    }

    public void shutDown() {
        Set<Map.Entry<String, AdminInteractClient>> adminClientEntries =  adminClientMap.entrySet();
        for(Map.Entry<String,  AdminInteractClient> adminClientEntry : adminClientEntries) {
            AdminInteractClient pushInteractClient = adminClientEntry.getValue();
            pushInteractClient.shutDown();
        }
        Set<Map.Entry<String, PushInteractClient>> pushClientEntries =  pusherClientMap.entrySet();
        for(Map.Entry<String, PushInteractClient> pushClientEntry : pushClientEntries) {
            PushInteractClient pushInteractClient = pushClientEntry.getValue();
            pushInteractClient.shutDown();
        }
        for (BusPushInteractClient busPushInteractClient : busPusherClients) {
            busPushInteractClient.shutDown();
        }
        if (bizMessageExecutor != null) {
            for(Executor executor : bizMessageExecutor) {
                if (executor instanceof ExecutorService) {
                    ((ExecutorService) executor).shutdown();
                }
            }
        }
    }

    public void sendTextMessage(String wsgId, String connId, String message) {
        AdminInteractClient adminInteractClient = adminClientMap.get(wsgId);
        if (adminInteractClient != null) {
            adminInteractClient.sendTextMessage(wsgId, connId, message);
            return;
        }

        PushInteractClient pushInteractClient = pusherClientMap.get(wsgId);
        if (pushInteractClient != null) {
            pushInteractClient.sendTextMessage(wsgId, connId, message);
            return;
        }

        if (!busPusherClients.isEmpty()) {
            int index = Math.abs(connId.hashCode()% busPusherClients.size());
            BusPushInteractClient busPushInteractClient = busPusherClients.get(index);
            busPushInteractClient.sendTextMessage(wsgId, connId, message);
            return;
        }

        throw new UnsupportedOperationException("can't find wsgId " + wsgId + ", please config admin pusher or bus pusher。");
    }

    public void sendBinaryMessage(String wsgId, String connId, byte[] message) {
        AdminInteractClient adminInteractClient = adminClientMap.get(wsgId);
        if (adminInteractClient != null) {
            adminInteractClient.sendPackBinaryMessage(wsgId, connId, message);
            return;
        }

        PushInteractClient pushInteractClient = pusherClientMap.get(wsgId);
        if (pushInteractClient != null) {
            pushInteractClient.sendPackBinaryMessage(wsgId, connId, message);
            return;
        }

        if (!busPusherClients.isEmpty()) {
            int index = Math.abs(connId.hashCode()% busPusherClients.size());
            BusPushInteractClient busPushInteractClient = busPusherClients.get(index);
            busPushInteractClient.sendPackBinaryMessage(wsgId, connId, message);
            return;
        }

        throw new UnsupportedOperationException("can't find wsgId " + wsgId + ", please config admin pusher or bus pusher。");
    }

    public void closeWsgClientConn(String wsgId, String connId, String reason) {
        AdminInteractClient adminInteractClient = adminClientMap.get(wsgId);
        if (adminInteractClient != null) {
            adminInteractClient.closeWsgClientConn(wsgId, connId, reason);
            return;
        }

        PushInteractClient pushInteractClient = pusherClientMap.get(wsgId);
        if (pushInteractClient != null) {
            pushInteractClient.closeWsgClientConn(wsgId, connId, reason);
            return;
        }

        if (!busPusherClients.isEmpty()) {
            int index = Math.abs(connId.hashCode()% busPusherClients.size());
            BusPushInteractClient busPushInteractClient = busPusherClients.get(index);
            busPushInteractClient.closeWsgClientConn(wsgId, connId, reason);
            return;
        }

        throw new UnsupportedOperationException("can't find wsgId " + wsgId + ", please config admin pusher or bus pusher。");
    }

    public MessageListener getMessageListener() {
        return messageListener;
    }

    public void setMessageListener(MessageListener messageListener) {
        this.messageListener = messageListener;
    }

    public int getBizMessageExecutorNum() {
        return bizMessageExecutorNum;
    }

    public void setBizMessageExecutorNum(int bizMessageExecutorNum) {
        this.bizMessageExecutorNum = bizMessageExecutorNum;
    }


    public Map<String, PushInteractClient> getPusherClientMap() {
        return pusherClientMap;
    }

    public Map<String, AdminInteractClient> getAdminClientMap() {
        return adminClientMap;
    }

    public Map<String, URI> getAdminMap() {
        return adminMap;
    }

    public Map<String, URI> getPusherMap() {
        return pusherMap;
    }

    public List<Executor> getBizMessageExecutor() {
        return bizMessageExecutor;
    }
}
