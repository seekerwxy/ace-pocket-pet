import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.FileReader;
import java.security.KeyStore;
import java.security.PrivateKey;
import java.security.Security;
import java.security.cert.CertificateFactory;
import java.security.cert.X509Certificate;

import org.bouncycastle.asn1.ASN1Primitive;
import org.bouncycastle.asn1.DERNull;
import org.bouncycastle.asn1.pkcs.PKCSObjectIdentifiers;
import org.bouncycastle.asn1.pkcs.PrivateKeyInfo;
import org.bouncycastle.asn1.pkcs.RSAPrivateKey;
import org.bouncycastle.asn1.x509.AlgorithmIdentifier;
import org.bouncycastle.jce.provider.BouncyCastleProvider;
import org.bouncycastle.openssl.PEMKeyPair;
import org.bouncycastle.openssl.PEMParser;
import org.bouncycastle.openssl.jcajce.JcaPEMKeyConverter;

/**
 * 把快应用 rpk 签名的 PEM 密钥（private.pem + certificate.pem）转换为安卓 JKS 密钥库。
 * 用法: java -cp bcprov.jar PemToJks.java <private.pem> <certificate.pem> <out.jks> <alias> <password>
 */
public class PemToJks {

    public static void main(String[] args) throws Exception {
        String keyPem = args[0];
        String certPem = args[1];
        String outJks = args[2];
        String alias = args[3];
        String pass = args[4];

        Security.addProvider(new BouncyCastleProvider());

        // 1. 解析私钥（支持 PKCS#1 "RSA PRIVATE KEY" 与 PKCS#8 两种格式）
        PrivateKey privateKey;
        try (PEMParser parser = new PEMParser(new FileReader(keyPem))) {
            Object obj = parser.readObject();
            JcaPEMKeyConverter conv = new JcaPEMKeyConverter().setProvider("BC");
            if (obj instanceof PEMKeyPair) {
                privateKey = conv.getKeyPair((PEMKeyPair) obj).getPrivate();
            } else if (obj instanceof RSAPrivateKey) {
                RSAPrivateKey rsa = (RSAPrivateKey) obj;
                PrivateKeyInfo pki = new PrivateKeyInfo(
                        new AlgorithmIdentifier(PKCSObjectIdentifiers.rsaEncryption, DERNull.INSTANCE),
                        rsa);
                privateKey = conv.getPrivateKey(pki);
            } else if (obj instanceof PrivateKeyInfo) {
                privateKey = conv.getPrivateKey((PrivateKeyInfo) obj);
            } else {
                throw new IllegalStateException("无法识别的私钥格式: " + obj.getClass());
            }
        }

        // 2. 解析证书
        CertificateFactory cf = CertificateFactory.getInstance("X.509");
        X509Certificate cert;
        try (FileInputStream in = new FileInputStream(certPem)) {
            cert = (X509Certificate) cf.generateCertificate(in);
        }

        // 3. 生成 JKS
        KeyStore ks = KeyStore.getInstance("JKS");
        ks.load(null, null);
        ks.setKeyEntry(alias, privateKey, pass.toCharArray(), new java.security.cert.Certificate[]{cert});
        try (FileOutputStream out = new FileOutputStream(outJks)) {
            ks.store(out, pass.toCharArray());
        }
        System.out.println("OK JKS=" + outJks + " alias=" + alias + " cert=" + cert.getSubjectDN());
    }
}
