//
// Created by lhb on 2026/2/13.
//
#include "rclcpp/rclcpp.hpp"
#include "rm_server/srv/el_gamal_encrypt.hpp"
#include "rm_server/msg/get_el_gamal_params.hpp"
#include "std_msgs/msg/int64.hpp"
#include <ctime>
#include <iostream>
#include "culculate.h"

using GetParams = rm_server::msg::GetElGamalParams; //p与a话题接口
using Encrypt = rm_server::srv::ElGamalEncrypt; //y1与y2服务接口
using namespace std::chrono_literals;
uint8_t step = 0; //记录状态

class ElgamalClient : public rclcpp::Node {
public:
    ElgamalClient() : Node("elgamal_client") {
        srand(time(nullptr));
        result_pub_ = this -> create_publisher<std_msgs::msg::Int64>("/elgamal_result", 10);
        encrypt_client_ = this -> create_client<Encrypt>("/elgamal_service");
        params_sub_ = this -> create_subscription<GetParams>("/elgamal_params", 10, [&]
        (GetParams::SharedPtr params)-> void {
             //接受p与a
             if (step == 0) {
                 p_ = params -> p;
                 auto a = params -> a;
                 n_ = rand() % (p_ - 1);
                 b_ = MonPow(a, n_, p_);
                 step = 1;
             }
             //发送b，接受y1,y2,并解密
             if (step == 1) {
                 //1.检测服务端是否上线
                 while (! this -> encrypt_client_ ->wait_for_service(1s)) {
                     if (! rclcpp::ok()) {
                         RCLCPP_ERROR(this->get_logger(),"等待服务上线过程中，rclcpp挂了");
                         return;
                     }
                     RCLCPP_INFO(this->get_logger(), "等待服务器上线中----");
                 }
                 //2.构建请求的对象
                 auto request = std::make_shared<Encrypt::Request>();
                 request -> public_key = b_;
                 //3.发送请求接受消息并解密
                 this -> encrypt_client_ -> async_send_request(request, [&]
                 (rclcpp::Client<Encrypt>::SharedFuture result_future)-> void {
                     auto response = result_future . get();
                     auto y1 = response -> y1;
                     auto y2 = response -> y2;
                     result_ = GetResult(y1, y2, n_, p_);
                     //4.发布解密结果
                     auto msg = std_msgs::msg::Int64();
                     msg . data = result_;
                     result_pub_ -> publish(msg);

                     step = 0; //重新接受话题
                 });
             }
        });
    }

private:
    rclcpp::Subscription<GetParams>::SharedPtr params_sub_;
    rclcpp::Client<Encrypt>::SharedPtr encrypt_client_;
    rclcpp::Publisher<std_msgs::msg::Int64>::SharedPtr result_pub_;
    uint64_t p_; //那个素数
    uint64_t n_; //密钥
    uint64_t b_; //公钥
    uint64_t result_; //解密结果
};

int main(int argc, char **argv) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<ElgamalClient>();
    rclcpp::spin(node);
    rclcpp::shutdown();
}
