package com.benmoha_benmaaouia.risep

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue

// Écran de liste des plantes, affichant les données en temps réel et permettant la navigation vers les détails

@Composable
// Fonction principale de l'écran de liste des plantes
fun PlantListScreen(onNavigateToDetails: (String) -> Unit, viewModel: PlantViewModel = androidx.lifecycle.viewmodel.compose.viewModel()) {
    val plantData by viewModel.plantData.collectAsState()

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(Color(0xFFF8F9FA))
            .padding(horizontal = 20.dp)
    ) {
        Spacer(modifier = Modifier.height(48.dp))
        
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text(
                text = "Mes Plantes",
                fontSize = 28.sp,
                fontWeight = FontWeight.Bold,
                color = Color(0xFF333333)
            )
        }

        Spacer(modifier = Modifier.height(24.dp))

        // Liste des plantes
        LazyColumn(
            verticalArrangement = Arrangement.spacedBy(16.dp),
            contentPadding = PaddingValues(bottom = 100.dp)
        ) {
            // On affiche l'ESP32 connecté à Firebase
            item {
                PlantCardLive(
                    plantData = plantData, 
                    plantId = "esp32_plant_01", 
                    plantName = "Monstera Bureau", 
                    onNavigateToDetails = onNavigateToDetails,
                    onWaterPlant = { viewModel.triggerManualWatering() } // On connecte le bouton arroser
                )
            }
        }
    }
}

@Composable
// Carte représentant une plante avec ses données en temps réel et les actions possibles
fun PlantCardLive(plantData: FirebasePlantData, plantId: String, plantName: String, onNavigateToDetails: (String) -> Unit, onWaterPlant: () -> Unit) {
    val isCritical = plantData.soilMoisture < 1000
    val statusColor = if (isCritical) Color(0xFFE53935) else Color(0xFF4CAF50)

    Card(
        modifier = Modifier.fillMaxWidth(),
        shape = RoundedCornerShape(16.dp),
        colors = CardDefaults.cardColors(containerColor = Color.White),
        elevation = CardDefaults.cardElevation(defaultElevation = 2.dp)
    ) {
        Row(modifier = Modifier.height(IntrinsicSize.Min)) {
            // Bandeau couleur à gauche
            Box(
                modifier = Modifier
                    .width(6.dp)
                    .fillMaxHeight()
                    .background(statusColor)
            )
            
            Column(modifier = Modifier.padding(16.dp).fillMaxWidth()) {
                // Ligne 1 : Nom et point d'état
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "$plantName",
                        fontSize = 18.sp,
                        fontWeight = FontWeight.Bold,
                        color = Color(0xFF333333)
                    )
                    Box(
                        modifier = Modifier
                            .size(10.dp)
                            .background(statusColor, CircleShape)
                    )
                }

                Spacer(modifier = Modifier.height(16.dp))

                // Ligne 2 : Données
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    Text(
                        text = "${plantData.soilMoisture}", 
                        color = if (isCritical) Color.Red else Color(0xFF2196F3),
                        fontWeight = FontWeight.Bold
                    )
                    Text(text = "${plantData.temperature}°C", color = Color.Gray)
                    Text(text = "${plantData.lightLevel}lx", color = Color.Gray)
                }

                Spacer(modifier = Modifier.height(16.dp))

                // Ligne 3 : Boutons
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(12.dp)
                ) {
                    OutlinedButton(
                        onClick = { onNavigateToDetails(plantId) },
                        modifier = Modifier.weight(1f),
                        shape = RoundedCornerShape(12.dp)
                    ) {
                        Text("Détails", color = Color.Gray)
                    }
                    
                    Button(
                        onClick = onWaterPlant,
                        modifier = Modifier.weight(1f),
                        colors = ButtonDefaults.buttonColors(containerColor = Color(0xFFE3F2FD)),
                        shape = RoundedCornerShape(12.dp),
                        elevation = ButtonDefaults.buttonElevation(0.dp)
                    ) {
                        Text("💦 Arroser", color = Color(0xFF1E88E5), fontWeight = FontWeight.Bold)
                    }
                }
            }
        }
    }
}

