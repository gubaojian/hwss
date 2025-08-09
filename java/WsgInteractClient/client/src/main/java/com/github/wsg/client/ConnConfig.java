package com.github.wsg.client;

import java.io.FileNotFoundException;
import java.net.URI;
import java.net.URL;
import java.util.HashMap;
import java.util.Map;

public class ConnConfig {
    private String targetId;
    private URI connectServerUri;
    private String connectServerIp;
    private URL certFileUrl;
    private boolean trustSystemCert = true;
    private Map<String, String> httpHeaders;


    public ConnConfig() {

    }

    public ConnConfig(String targetId, URI connectServerUri, String connectIp) {
        this.targetId = targetId;
        this.connectServerUri = connectServerUri;
        this.connectServerIp = connectIp;
    }

    public String getTargetId() {
        return targetId;
    }

    public void setTargetId(String targetId) {
        this.targetId = targetId;
    }

    public URI getConnectServerUri() {
        return connectServerUri;
    }

    public void setConnectServerUri(URI connectServerUri) {
        this.connectServerUri = connectServerUri;
    }

    public void setConnectServerUri(String connectServerUri) {
        this.connectServerUri = URI.create(connectServerUri);
    }

    public String getConnectServerIp() {
        return connectServerIp;
    }

    public void setConnectServerIp(String connectServerIp) {
        this.connectServerIp = connectServerIp;
    }

    public URL getCertFileUrl() {
        return certFileUrl;
    }

    public void setCertFileUrl(URL certFileUrl) {
        this.certFileUrl = certFileUrl;
        if (certFileUrl == null) {
            throw new IllegalArgumentException("certFileUrl should not be null");
        }
    }

    public void setCertFileUrl(String classPathResourceFile) {
        this.certFileUrl = ConnConfig.class.getResource(classPathResourceFile);
        if (certFileUrl == null) {
            if (classPathResourceFile.charAt(0) == '/') {
                this.certFileUrl = ConnConfig.class.getResource(classPathResourceFile.substring(1, classPathResourceFile.length()));
            } else {
               this.certFileUrl =  ConnConfig.class.getResource("/" + classPathResourceFile);
            }
        }
        if (certFileUrl == null) {
            throw new RuntimeException(new FileNotFoundException(classPathResourceFile));
        }
    }

    public boolean isTrustSystemCert() {
        return trustSystemCert;
    }

    public void setTrustSystemCert(boolean trustSystemCert) {
        this.trustSystemCert = trustSystemCert;
    }

    public Map<String, String> getHttpHeaders() {
        return httpHeaders;
    }

    public void setHttpHeaders(Map<String, String> httpHeaders) {
        this.httpHeaders = httpHeaders;
    }

    public void addHttpHeader(String name, String value) {
        if (this.httpHeaders == null) {
            this.httpHeaders = new HashMap<>();
        }
        httpHeaders.put(name, value);
    }

    public boolean isWssProtocol() {
        if (connectServerUri == null) {
            return false;
        }
        String scheme = connectServerUri.getScheme();
        if (scheme == null) {
            return false;
        }
        if ("wss".equals(scheme.toLowerCase()) || "https".equals(scheme.toLowerCase())) {
            return true;
        }
        return false;
    }

}
